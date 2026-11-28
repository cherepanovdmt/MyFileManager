#include "filepane.h"
#include "thememanager.h"
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QDrag>
#include <QApplication>
#include <QDesktopServices>
#include <QUrl>
#include <QFileInfo>
#include <QDir>
#include <QMessageBox>
#include <QClipboard>
#include <QMimeData>
#include <QUrl>
#include <QInputDialog>
#include <Theme.h>
#include <QVariantAnimation>
#include <QSet>
#include <QScrollBar>

FilePane::FilePane(QFileSystemModel *model, QWidget *parent)
    : QFrame(parent), m_model(model)
{
    setObjectName("FilePaneCard");
    setFrameShape(QFrame::NoFrame);
    setAttribute(Qt::WA_TranslucentBackground);
    setStyleSheet("#FilePaneCard { background: transparent; border: none; }");


    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    // ==========================================
    // Шапка карточки панели (как в макете Figma)
    // ==========================================
    m_headerBar = new QWidget(this);
    m_headerBar->setObjectName("PaneHeaderBar");
    m_headerBar->setFixedHeight(34);
    m_headerBar->setStyleSheet("#PaneHeaderBar { background: transparent; border: none; }");
    m_headerBar->installEventFilter(this);

    QHBoxLayout *headerLayout = new QHBoxLayout(m_headerBar);
    headerLayout->setContentsMargins(8, 12, 8, 0);
    headerLayout->setSpacing(4); //она задаёт расстояние в 4 пикселя между невидимым спейсером слева

    // Невидимый спейсер слева такой же ширины, как кнопка закрытия справа,
    // чтобы заголовок папки стоял строго по центру карточки до пикселя
    QWidget *leftSpacer = new QWidget(m_headerBar);
    leftSpacer->setFixedSize(20, 20);

    m_titleLabel = new QLabel("Компьютер", m_headerBar);
    m_titleLabel->setAlignment(Qt::AlignCenter);
    m_titleLabel->setStyleSheet(
        "QLabel {"
        "  color: #2C2C2E;"
        "  font-size: 12px;"
        "  font-weight: 500;"
        "  background: transparent;"
        "}"
    );
    m_titleLabel->setAttribute(Qt::WA_TransparentForMouseEvents);

    m_closeBtn = new QPushButton("×", m_headerBar);
    m_closeBtn->setFixedSize(20, 20);
    m_closeBtn->setToolTip("Закрыть панель");
    m_closeBtn->setCursor(Qt::PointingHandCursor);
    m_closeBtn->setStyleSheet(
        "QPushButton {"
        "  border: none;"
        "  background: transparent;"
        "  color: #555555;"
        "  font-size: 15px;"
        "  font-weight: bold;"
        "  border-radius: 4px;"
        "  padding-bottom: 2px;"
        "}"
        "QPushButton:hover {"
        "  background-color: rgba(0, 0, 0, 22);"
        "  color: #111111;"
        "}"
    );
    m_closeBtn->hide();

    connect(m_closeBtn, &QPushButton::clicked, this, [this]() {
        emit closeRequested(this);
    });

    headerLayout->addWidget(leftSpacer);
    headerLayout->addWidget(m_titleLabel, 1);
    headerLayout->addWidget(m_closeBtn);

    layout->addWidget(m_headerBar);

    // Общий стиль для таблиц и сетки значков внутри карточки
    QString viewStyle =
        "QAbstractItemView {"
        "  background-color: transparent;"
        "  border: none;"
        "  outline: none;"
        "  color: #1C1C1E;"
        "}"
        "QListView::item {"
        "  border-radius: 10px;"
        "  padding: 4px;"
        "}"
        "QListView::item:selected {"
        "  background-color: rgba(10, 132, 255, 82);"
        "  color: #111111;"
        "}"
        "QListView::item:hover:!selected {"
        "  background-color: rgba(10, 132, 255, 40);"
        "}"
        "QTableView::item:selected {"
        "  background-color: rgba(10, 132, 255, 82);"
        "  color: #111111;"
        "}"
        "QTableView::item:hover:!selected {"
        "  background-color: rgba(10, 132, 255, 40);"
        "}"

        "QHeaderView::section {"
        "  background-color: #ECEAE3;"
        "  color: #444444;"
        "  border: none;"
        "  border-right: 1px solid #DCDAD2;"
        "  padding: 4px 6px;"
        "  font-size: 11px;"
        "}";

    // 1. Режим таблицы
    m_tableView = new QTableView(this);
    m_tableView->setModel(m_model);
    m_tableView->setStyleSheet(viewStyle);
    m_tableView->verticalHeader()->setVisible(false);
    m_tableView->verticalHeader()->setDefaultSectionSize(24);
    m_tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tableView->setShowGrid(false);
    m_tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_tableView->horizontalHeader()->setStretchLastSection(true);
    m_tableView->setColumnWidth(0, 220);

    // 2. Режим сетки крупных значков
    m_iconView = new QListView(this);
    m_iconView->setModel(m_model);
    m_iconView->setStyleSheet(viewStyle);
    m_iconView->setViewMode(QListView::IconMode);
    m_iconView->setResizeMode(QListView::Adjust);
    m_iconView->setMovement(QListView::Static);
    m_iconView->setWordWrap(true);
    m_iconView->setUniformItemSizes(true);
//    m_iconView->setLayoutMode(QListView::Batched);
//    m_iconView->setBatchSize(40);

    m_iconView->setSpacing(10);
    m_iconView->hide();

    setupView(m_tableView);
    setupView(m_iconView);
    m_tableView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_iconView->setSelectionMode(QAbstractItemView::ExtendedSelection);

    layout->addWidget(m_tableView, 1);
    layout->addWidget(m_iconView, 1);

    m_currentView = m_tableView;
    updateGridMetrics();
}

void FilePane::setupView(QAbstractItemView *view)
{
    view->setSelectionMode(QAbstractItemView::ExtendedSelection);
    view->setContextMenuPolicy(Qt::CustomContextMenu);
    view->setAcceptDrops(true);
    view->viewport()->setAcceptDrops(true);
    view->viewport()->installEventFilter(this);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    connect(view, &QAbstractItemView::doubleClicked, this, [this](const QModelIndex &index) {
        emit activated(this);
        if (!index.isValid()) return;
        QString path = m_model->filePath(index);
        if (QFileInfo(path).isDir()) {
            setCurrentPath(path);
        } else {
            QDesktopServices::openUrl(QUrl::fromLocalFile(path));
        }
    });

    connect(view, &QAbstractItemView::customContextMenuRequested, this, [this](const QPoint &pos) {
        emit activated(this);
        emit contextMenuRequested(this, pos);
    });
}

void FilePane::setViewMode(ViewMode mode)
{
    if (m_viewMode == mode) return;
    m_viewMode = mode;

    if (m_viewMode == TableMode) {
        m_iconView->hide();
        m_tableView->show();
        m_currentView = m_tableView;
    } else {
        m_tableView->hide();
        m_iconView->show();
        m_currentView = m_iconView;
        updateGridMetrics();
    }

    QModelIndex idx = m_model->index(m_currentPath);
    if (idx.isValid() || m_currentPath.isEmpty()) {
        m_currentView->setRootIndex(idx);
    }
}

void FilePane::setIconSizePx(int size)
{
    m_iconSizePx = qBound(24, size, 192);
    updateGridMetrics();
}

void FilePane::updateGridMetrics()
{
    m_iconView->setIconSize(QSize(m_iconSizePx, m_iconSizePx));
    int cellW = qMax(96, m_iconSizePx + 40);
    int cellH = m_iconSizePx + 44;
    m_iconView->setGridSize(QSize(cellW, cellH));
    m_iconView->doItemsLayout();
}

void FilePane::setCurrentPath(const QString &path)
{
    m_currentPath = path;
    QModelIndex idx = m_model->index(path);
    if (idx.isValid() || path.isEmpty()) {
        m_tableView->setRootIndex(idx);
        m_iconView->setRootIndex(idx);
    } else {
        // Если путь битый, откатываемся в корень
        m_tableView->setRootIndex(QModelIndex());
        m_iconView->setRootIndex(QModelIndex());
    }
    // ... дальше обновление заголовка ...

    // Обновляем заголовок по центру шапки карточки
    if (path.isEmpty()) {
        m_titleLabel->setText("Компьютер");
    } else {
        QFileInfo info(path);
        QString title = info.fileName();
        if (title.isEmpty()) {
            title = QDir::toNativeSeparators(path); // Для корня диска вроде C:
        }
        m_titleLabel->setText(title);
    }

    emit pathChanged(m_currentPath);
}

void FilePane::setActive(bool active)
{
    m_isActive = active;
    updateCardStyle();
}

void FilePane::setClosable(bool closable)
{
    if (m_closeBtn) {
        m_closeBtn->setVisible(closable);
    }
}

void FilePane::updateCardStyle()
{
    update();
}


void FilePane::highlightMatches(const QString &query)
{
    QItemSelectionModel *selModel = m_currentView->selectionModel();
    if (!selModel) return;

    selModel->clearSelection();

    QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) return;

    QModelIndex rootIdx = m_currentView->rootIndex();
    int rows = m_model->rowCount(rootIdx);
    bool scrolled = false;

    QItemSelectionModel::SelectionFlags flags = (m_viewMode == TableMode)
        ? (QItemSelectionModel::Select | QItemSelectionModel::Rows)
        : QItemSelectionModel::Select;

    for (int row = 0; row < rows; ++row) {
        QModelIndex idx = m_model->index(row, 0, rootIdx);
        if (!idx.isValid()) continue;

        QString fileName = m_model->fileName(idx);
        if (fileName.contains(trimmed, Qt::CaseInsensitive)) {
            selModel->select(idx, flags);
            if (!scrolled) {
                m_currentView->scrollTo(idx);
                scrolled = true;
            }
        }
    }
}

bool FilePane::eventFilter(QObject *watched, QEvent *event)
{
    // Перетаскивание панели за верхнюю шапку (m_headerBar)
    if (watched == m_headerBar) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto *me = static_cast<QMouseEvent*>(event);
            emit activated(this);
            if (me->button() == Qt::LeftButton) {
                startPaneDrag(me->globalPos());
                return true;
            }
        } else if (event->type() == QEvent::MouseMove) {
            auto *me = static_cast<QMouseEvent*>(event);
            if (m_isDraggingPane) {
                updatePaneDrag(me->globalPos());
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            if (m_isDraggingPane) {
                auto *me = static_cast<QMouseEvent*>(event);
                bool wasSpawned = m_ghostSpawned;
                endPaneDrag(me->globalPos());
                if (wasSpawned) return true;
            }
        }

                return QFrame::eventFilter(watched, event);
                }
    if (m_isDraggingPane && (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::FocusOut)) {
        if (m_dragEmitted) {
            return QFrame::eventFilter(watched, event);
        }
        m_isDraggingPane = false;
        m_ghostSpawned = false;
        m_isDetached = false;
        emit paneDragStateChanged(this, false);
        setCursor(Qt::ArrowCursor);
        if (m_ghost) {
            m_ghost->hide();
            m_ghost->deleteLater();
            m_ghost = nullptr;
        }
    }

                // События внутри списка файлов
    if (watched == m_tableView->viewport() || watched == m_iconView->viewport()) {
        QAbstractItemView *view = (watched == m_iconView->viewport())
            ? static_cast<QAbstractItemView*>(m_iconView)
            : static_cast<QAbstractItemView*>(m_tableView);

        // 0. Ctrl + Колесо мыши
        if (event->type() == QEvent::Wheel) {
            auto *we = static_cast<QWheelEvent*>(event);

                if (we->modifiers() & Qt::ControlModifier) {
                emit activated(this);
                int delta = we->angleDelta().y();
                if (delta != 0) {
                int step = (delta > 0) ? 12 : -12;
                if (m_viewMode == TableMode && delta > 0) {
                setViewMode(IconMode);
                setIconSizePx(48);
                } else if (m_viewMode == IconMode) {
                int nextSize = m_iconSizePx + step;
                if (nextSize < 32 && delta < 0) {
                setViewMode(TableMode);
                } else {
                setIconSizePx(nextSize);
                }
                }
                }
                return true;
                }
                }
                // 1. Нажатие кнопки мыши
                else if (event->type() == QEvent::MouseButtonPress) {
                auto me = static_cast<QMouseEvent*>(event);
                emit activated(this);
                if (me->button() == Qt::LeftButton) {
                QModelIndex idx = view->indexAt(me->pos());
                if (idx.isValid()) {
                m_isDraggingFile = true;
                m_isDraggingPane = false;
                m_dragStartPos = me->globalPos();
                m_draggedFilePath = m_model->filePath(idx);
                } else {
                view->clearSelection();
                m_isDraggingFile = false;
                startPaneDrag(me->globalPos());
                }
                }
                }
                // 2. Движение мыши с зажатой кнопкой
                else if (event->type() == QEvent::MouseMove) {
                auto me = static_cast<QMouseEvent*>(event);
                if (m_isDraggingFile && (me->buttons() & Qt::LeftButton)) {
                if ((me->globalPos() - m_dragStartPos).manhattanLength() >= QApplication::startDragDistance()) {
                    m_isDraggingFile = false;

                    QList<QUrl> urls;
                    QSet<QString> uniquePaths;
                    if (view->selectionModel()) {
                        for (const QModelIndex &sIdx : view->selectionModel()->selectedIndexes()) {
                            if (sIdx.column() != 0) continue;
                            QString p = m_model->filePath(sIdx);
                            if (!p.isEmpty() && !uniquePaths.contains(p)) {
                                uniquePaths.insert(p);
                                urls.append(QUrl::fromLocalFile(p));
                            }
                        }
                    }
                    if (urls.isEmpty() && !m_draggedFilePath.isEmpty()) {
                        urls.append(QUrl::fromLocalFile(m_draggedFilePath));
                    }
                    if (urls.isEmpty()) return true;

                    QMimeData *mimeData = new QMimeData;
                    mimeData->setUrls(urls);
                    QDrag *drag = new QDrag(this);
                    drag->setMimeData(mimeData);
                    drag->exec(Qt::CopyAction | Qt::MoveAction, Qt::CopyAction);
                    drag->deleteLater();
                    return true;
                }
                } else if (m_isDraggingPane) {
                updatePaneDrag(me->globalPos());
                return true;
                }
                }
                // 3. Отпускание кнопки мыши
                else if (event->type() == QEvent::MouseButtonRelease) {
                auto me = static_cast<QMouseEvent*>(event);
                m_isDraggingFile = false;
                if (m_isDraggingPane) {
                endPaneDrag(me->globalPos());
                return true;
                }
                }
                // 4. Вход перетаскиваемого файла в область панели
                else if (event->type() == QEvent::DragEnter) {
                auto de = static_cast<QDragEnterEvent*>(event);
                if (de->mimeData()->hasUrls()) {
                de->acceptProposedAction();
                return true;
                }
                }
                // 5. Перемещение файла над панелью
                else if (event->type() == QEvent::DragMove) {
                auto dme = static_cast<QDragMoveEvent*>(event);
                if (dme->mimeData()->hasUrls()) {
                QModelIndex idx = view->indexAt(dme->pos());
                if (idx.isValid() && QFileInfo(m_model->filePath(idx)).isDir()) {
                view->setCurrentIndex(idx);
                } else {
                view->clearSelection();
                }
                if (dme->keyboardModifiers() & Qt::ControlModifier) {
                dme->setDropAction(Qt::CopyAction);
                } else {
                dme->setDropAction(Qt::MoveAction);
                }
                dme->accept();
                return true;
                }
                }
                // 6. Сброс файла (Drop)
                else if (event->type() == QEvent::Drop) {
                auto dropEvent = static_cast<QDropEvent*>(event);
                if (!dropEvent->mimeData()->hasUrls()) return false;
                emit activated(this);
                QString targetDir = m_currentPath;
                QModelIndex idx = view->indexAt(dropEvent->pos());
                if (idx.isValid()) {
                QString hoveredPath = m_model->filePath(idx);
                if (QFileInfo(hoveredPath).isDir()) {
                targetDir = hoveredPath;
                }
                }
                if (targetDir.isEmpty()) return false;
                bool isCopy = (dropEvent->keyboardModifiers() & Qt::ControlModifier)
                || (dropEvent->dropAction() == Qt::CopyAction);
                performFileDrop(dropEvent->mimeData()->urls(), targetDir, isCopy);
                dropEvent->acceptProposedAction();
                return true;
                }
                }
                return QFrame::eventFilter(watched, event);
                }
void FilePane::setContentFrozen(bool frozen)
{
    if (m_iconView) {
        m_iconView->setResizeMode(frozen ? QListView::Fixed : QListView::Adjust);
        if (!frozen) {
            if (m_iconView->horizontalScrollBar()) {
                m_iconView->horizontalScrollBar()->setValue(0);
            }
            updateGridMetrics();
            m_iconView->viewport()->update();
        }
    }
}


void FilePane::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const ThemeConfig &cfg = ThemeManager::instance()->current();

    QRectF cardRect = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath path;
    path.addRoundedRect(cardRect, Theme::kCardRadius, Theme::kCardRadius);

    p.fillPath(path, cfg.workspace);

    QColor borderCol = cfg.contour;
    if (m_isActive) {
        borderCol = borderCol.lighter(135);
        p.setPen(QPen(borderCol, 1.4));
    } else {
        p.setPen(QPen(borderCol, 1.0));
    }
    p.drawPath(path);
}


void FilePane::performFileDrop(const QList<QUrl> &urls, const QString &targetDir, bool isCopy)
                {
                QDir destDir(targetDir);
                if (!destDir.exists()) return;
                for (const QUrl &url : urls) {
                if (!url.isLocalFile()) continue;
                QString srcPath = QDir::cleanPath(url.toLocalFile());
                QFileInfo srcInfo(srcPath);
                if (!srcInfo.exists()) continue;
                QString dstPath = QDir::cleanPath(destDir.filePath(srcInfo.fileName()));
                if (srcPath == dstPath) continue;
                if (srcInfo.isDir() && dstPath.startsWith(srcPath + "/")) {
                QMessageBox::warning(this, "Ошибка", "Нельзя перенести папку саму в себя.");
                continue;
                }
                if (QFileInfo::exists(dstPath)) {
                auto reply = QMessageBox::question(
                this,
                "Подтверждение",
                QString("«%1» уже существует в папке назначения. Заменить?").arg(srcInfo.fileName()),
                QMessageBox::Yes | QMessageBox::No
                );
                if (reply != QMessageBox::Yes) continue;
                if (QFileInfo(dstPath).isDir()) {
                QDir(dstPath).removeRecursively();
                } else {
                QFile::remove(dstPath);
                }
                }
                bool ok = false;
                if (isCopy) {
                ok = srcInfo.isDir() ? copyRecursively(srcPath, dstPath) : QFile::copy(srcPath, dstPath);
                } else {
                ok = QFile::rename(srcPath, dstPath);
                if (!ok) {
                ok = srcInfo.isDir() ? copyRecursively(srcPath, dstPath) : QFile::copy(srcPath, dstPath);
                if (ok) {
                if (srcInfo.isDir()) {
                QDir(srcPath).removeRecursively();
                } else {
                QFile::remove(srcPath);
                }
                }
                }
                }
                if (!ok) {
                QMessageBox::warning(this, "Ошибка", QString("Не удалось обработать «%1».").arg(srcInfo.fileName()));
                }
                }
                }
                bool FilePane::copyRecursively(const QString &srcPath, const QString &dstPath)
                {
                QFileInfo srcInfo(srcPath);
                if (srcInfo.isDir()) {
                QDir dstDir(dstPath);
                if (!dstDir.exists() && !QDir().mkpath(dstPath)) {
                return false;
                }
                QDir srcDir(srcPath);
                const QStringList entries = srcDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
                for (const QString &entry : entries) {
                if (!copyRecursively(srcDir.filePath(entry), dstDir.filePath(entry))) {
                return false;
                }
                }
                return true;
                } else {
                return QFile::copy(srcPath, dstPath);
                }
                }
                void FilePane::mousePressEvent(QMouseEvent *event)
                {
                emit activated(this);
                if (event->button() == Qt::LeftButton) {
                startPaneDrag(event->globalPos());
                }
                QFrame::mousePressEvent(event);
                }
                void FilePane::mouseMoveEvent(QMouseEvent *event)
                {
                if (m_isDraggingPane) {
                updatePaneDrag(event->globalPos());
                }
                QFrame::mouseMoveEvent(event);
                }
                void FilePane::mouseReleaseEvent(QMouseEvent *event)
                {
                if (m_isDraggingPane) {
                endPaneDrag(event->globalPos());
                }
                QFrame::mouseReleaseEvent(event);
                }
                FloatingPaneGhost::FloatingPaneGhost(const QString &folderTitle, const QRect &startRect, const QPoint &cursorPos)
                    : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::WindowTransparentForInput),
                      m_title(folderTitle),
                      m_folderIcon(":/icons/icons/folder.png")
                {

                        Q_UNUSED(startRect);
                        setAttribute(Qt::WA_TranslucentBackground);
                        setAttribute(Qt::WA_ShowWithoutActivating);
                        setAttribute(Qt::WA_TransparentForMouseEvents, true);

                    const int targetW = 240;
                    const int targetH = 175;
                    const int pad = 20;

                    m_anchorOffset = QPoint(targetW / 2 + pad, 18 + pad);
                    setFixedSize(targetW + pad * 2, targetH + pad * 2);
                    move(cursorPos - m_anchorOffset);
                    show();

                    auto *anim = new QVariantAnimation(this);
                    anim->setDuration(130);
                    anim->setStartValue(0.0);
                    anim->setEndValue(1.0);
                    anim->setEasingCurve(QEasingCurve::OutCubic);
                    connect(anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
                        m_progress = v.toReal();
                        update();
                    });
                    anim->start(QAbstractAnimation::DeleteWhenStopped);
                }

                void FloatingPaneGhost::updateCursorPos(const QPoint &cursorPos)
                {
                    move(cursorPos - m_anchorOffset);
                }


                QRect FloatingPaneGhost::currentCardRect() const
                {
                    const int inset = qRound((1.0 - m_progress) * 14);
                    const QRect localCard = rect().adjusted(20 - inset, 20 - inset, -20 + inset, -20 + inset);
                    return QRect(mapToGlobal(localCard.topLeft()), localCard.size());
                }

                void FloatingPaneGhost::paintEvent(QPaintEvent *)
                {
                    const int inset = qRound((1.0 - m_progress) * 14);
                    QPainter p(this);
                    p.setRenderHint(QPainter::Antialiasing, true);

                    const QRect cardRect = rect().adjusted(20 - inset, 20 - inset, -20 + inset, -20 + inset);

                    for (int i = 4; i >= 1; --i) {
                        QPainterPath shadowPath;
                        shadowPath.addRoundedRect(cardRect.adjusted(-i * 1.5, -i * 0.5, i * 1.5, i * 2.5), 12 + i, 12 + i);
                        p.fillPath(shadowPath, QColor(0, 0, 0, 14 - i * 2));
                    }

                    QPainterPath cardPath;
                    cardPath.addRoundedRect(cardRect, Theme::kCardRadius, Theme::kCardRadius);
                    p.fillPath(cardPath, Theme::surfaceColor());

                    QPainterPath headerPath;
                    headerPath.addRoundedRect(QRect(cardRect.left(), cardRect.top(), cardRect.width(), 36), Theme::kCardRadius, Theme::kCardRadius);
                    p.fillPath(headerPath.intersected(cardPath), QColor(255, 255, 255, 50));

                    p.setPen(QColor("#1C1C1E"));
                    p.setFont(QFont("Segoe UI", 9, QFont::Medium));
                    p.drawText(QRect(cardRect.left() + 12, cardRect.top() + 8, cardRect.width() - 24, 20), Qt::AlignCenter, m_title);

                    if (!m_folderIcon.isNull()) {
                        const int iconSize = 44;
                        const QRect iconRect(
                            cardRect.center().x() - iconSize / 2,
                            cardRect.top() + 36 + (cardRect.height() - 36 - iconSize) / 2,
                            iconSize,
                            iconSize
                        );
                        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
                        p.drawPixmap(iconRect, m_folderIcon);
                    }
                }

                    // 5. Тонкая контурная рамка
//                    if (m_canDock) {
//                        p.setPen(QPen(QColor("#007AFF"), 2));
//                    } else {
//                        p.setPen(QPen(QColor(0, 0, 0, 50), 1));
//                    }
//                    p.drawRoundedRect(cardRect, 12, 12);
//                }

                void FilePane::startPaneDrag(const QPoint &globalPos)
                {
                    if (m_isDraggingPane) return;
                    m_isDraggingPane = true;
                    m_ghostSpawned = false;
                    m_dragEmitted = false;
                    m_dragStartPos = globalPos;
                }

                void FilePane::updatePaneDrag(const QPoint &globalPos)
                {
                    if (!m_isDraggingPane) return;

                    // Создаём призрак только после сдвига > 24px (как на вашей блок-схеме)
                    if (!m_ghostSpawned) {
                        if ((globalPos - m_dragStartPos).manhattanLength() < 24) {
                            return;
                        }
                        m_ghostSpawned = true;
                        m_isDetached = true;
                        emit paneDragStateChanged(this, true);

                        QString title = m_titleLabel ? m_titleLabel->text() : QFileInfo(m_currentPath).fileName();
                        if (title.isEmpty()) title = "Компьютер";

                        QRect startRect(mapToGlobal(QPoint(0, 0)), size());
                        m_ghost = new FloatingPaneGhost(title, startRect, globalPos);
                        setCursor(Qt::ClosedHandCursor);
                    }

                    if (m_ghost) {
                        m_ghost->updateCursorPos(globalPos);
                    }
                }

                void FilePane::endPaneDrag(const QPoint &globalPos)
                {
                    if (!m_isDraggingPane) return;
                    m_isDraggingPane = false;
                    setCursor(Qt::ArrowCursor);

                    if (!m_ghostSpawned) {
                        return;
                    }

                    m_ghostSpawned = false;
                    m_isDetached = false;
                    emit paneDragStateChanged(this, false);

                    QRect ghostRect;
                    FloatingPaneGhost *releasedGhost = m_ghost;
                    if (m_ghost) {
                        ghostRect = m_ghost->currentCardRect();
                        m_ghost = nullptr; // Передаём владение в MainWindow
                    }

                    QWidget *topWin = this->window();
                    bool outsideWindow = !topWin || !topWin->frameGeometry().contains(globalPos);

                    if (outsideWindow) {
                        m_dragEmitted = true;
                        emit paneDraggedOut(this, globalPos, ghostRect, releasedGhost);
                    } else {
                        if (releasedGhost) {
                            releasedGhost->hide();
                            releasedGhost->deleteLater();
                        }
                    }
                }


                // ==========================================
                // Системный буфер обмена (Ctrl+C / Ctrl+X / Ctrl+V) и переименование (F2)
                // ==========================================
                void FilePane::copySelectionToClipboard(bool cut)
                {
                    if (!m_currentView || !m_currentView->selectionModel()) return;

                    QModelIndexList selected = m_currentView->selectionModel()->selectedRows();
                    if (selected.isEmpty()) {
                        selected = m_currentView->selectionModel()->selectedIndexes();
                    }

                    QList<QUrl> urls;
                    QSet<QString> uniquePaths;
                    for (const QModelIndex &idx : selected) {
                        if (idx.column() != 0) continue;
                        QString path = m_model->filePath(idx);
                        if (!path.isEmpty() && !uniquePaths.contains(path)) {
                            uniquePaths.insert(path);
                            urls.append(QUrl::fromLocalFile(path));
                        }
                    }

                    if (urls.isEmpty()) return;

                    QMimeData *mimeData = new QMimeData();
                    mimeData->setUrls(urls);
                    // Специальный флаг вырезания (понимают и Windows Explorer, и Linux файловые менеджеры)
                    mimeData->setData("application/x-myfm-cut", cut ? "1" : "0");

                    QApplication::clipboard()->setMimeData(mimeData);
                }

                void FilePane::pasteFromClipboard()
                {
                    if (m_currentPath.isEmpty()) return;

                    const QMimeData *mimeData = QApplication::clipboard()->mimeData();
                    if (!mimeData || !mimeData->hasUrls()) return;

                    bool isCut = (mimeData->data("application/x-myfm-cut") == "1");
                    QList<QUrl> urls = mimeData->urls();

                    for (const QUrl &url : urls) {
                        if (!url.isLocalFile()) continue;
                        QString srcPath = url.toLocalFile();
                        QFileInfo srcInfo(srcPath);
                        if (!srcInfo.exists()) continue;

                        QString dstPath = QDir(m_currentPath).filePath(srcInfo.fileName());

                        // Если вставляем копию в ту же самую папку — добавляем суффикс " - копия"
                        if (QFileInfo::exists(dstPath)) {
                            if (isCut && QDir::cleanPath(srcPath) == QDir::cleanPath(dstPath)) {
                                continue;
                            }
                            QString base = srcInfo.completeBaseName();
                            QString ext = srcInfo.suffix();
                            int counter = 1;
                            do {
                                QString newName = ext.isEmpty()
                                    ? QString("%1 - копия (%2)").arg(base).arg(counter++)
                                    : QString("%1 - копия (%2).%3").arg(base).arg(counter++).arg(ext);
                                dstPath = QDir(m_currentPath).filePath(newName);
                            } while (QFileInfo::exists(dstPath));
                        }

                        if (isCut) {
                            if (!QFile::rename(srcPath, dstPath)) {
                                if (srcInfo.isDir() ? copyRecursively(srcPath, dstPath) : QFile::copy(srcPath, dstPath)) {
                                    if (srcInfo.isDir()) QDir(srcPath).removeRecursively();
                                    else QFile::remove(srcPath);
                                }
                            }
                        } else {
                            if (srcInfo.isDir()) {
                                copyRecursively(srcPath, dstPath);
                            } else {
                                QFile::copy(srcPath, dstPath);
                            }
                        }
                    }

                    if (isCut) {
                        QApplication::clipboard()->clear();
                    }
                }

                void FilePane::renameSelectedItem()
                {
                    if (!m_currentView) return;
                    QModelIndex idx = m_currentView->currentIndex();
                    if (!idx.isValid()) return;

                    QString path = m_model->filePath(idx);
                    QFileInfo info(path);

                    bool ok = false;
                    QString newName = QInputDialog::getText(this, "Переименовать", "Новое имя:",
                                                            QLineEdit::Normal, info.fileName(), &ok);
                    if (ok && !newName.trimmed().isEmpty() && newName.trimmed() != info.fileName()) {
                        QFile::rename(path, info.dir().filePath(newName.trimmed()));
                    }
                }
