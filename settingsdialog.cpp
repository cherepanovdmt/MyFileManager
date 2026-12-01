#include "settingsdialog.h"
#include "platformhelper.h"
#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QSlider>
#include <QVBoxLayout>

SettingsDialog::SettingsDialog(QWidget *parent)
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint) {
  setAttribute(Qt::WA_TranslucentBackground);
  setAttribute(Qt::WA_DeleteOnClose);
  setFixedWidth(350);

  // Адаптивная высота: раскрываем полностью, если позволяет экран, иначе
  // включаем скролл
  QScreen *scr = QGuiApplication::primaryScreen();
  int maxH = scr ? int(scr->availableGeometry().height() * 0.88) : 820;
  setMaximumHeight(maxH);
  resize(350, qMin(940, maxH));

  auto *rootLayout = new QVBoxLayout(this);
  rootLayout->setContentsMargins(16, 12, 16, 14);
  rootLayout->setSpacing(10);

  // 1. Шапка: Заголовок "Settings" по центру и красный крестик справа
  auto *topRow = new QHBoxLayout();
  topRow->setContentsMargins(0, 0, 0, 0);
  auto *leftSpacer = new QWidget(this);
  leftSpacer->setFixedSize(26, 26);

  auto *titleLabel = new QLabel("Settings", this);
  titleLabel->setAlignment(Qt::AlignCenter);
  titleLabel->setStyleSheet("font-size: 15px; font-weight: 600; color: "
                            "#1d1d1f; background: transparent;");

  auto *closeBtn = new QPushButton("✕", this);
  closeBtn->setFixedSize(26, 26);
  closeBtn->setCursor(Qt::PointingHandCursor);
  closeBtn->setStyleSheet(
      "QPushButton { color: #e03131; font-size: 16px; font-weight: bold; "
      "border: none; background: transparent; border-radius: 13px; }"
      "QPushButton:hover { background: rgba(224, 49, 49, 0.14); }");
  connect(closeBtn, &QPushButton::clicked, this, &QWidget::close);

  topRow->addWidget(leftSpacer);
  topRow->addWidget(titleLabel, 1);
  topRow->addWidget(closeBtn);
  rootLayout->addLayout(topRow);

  // 2. Блок управления пресетами (как на макете Figma)
  auto *presetRow1 = new QHBoxLayout();
  presetRow1->setSpacing(8);

  auto *userPresetsLbl = new QLabel("User presets", this);
  userPresetsLbl->setStyleSheet("font-size: 13px; font-weight: 500; color: "
                                "#1d1d1f; background: transparent;");

  m_userPresetToggle = new QCheckBox(this);
  m_userPresetToggle->setCursor(Qt::PointingHandCursor);
  m_userPresetToggle->setStyleSheet(
      "QCheckBox::indicator { width: 18px; height: 18px; border-radius: 9px; "
      "border: 1px solid #adb5bd; background: rgba(255,255,255,0.8); }"
      "QCheckBox::indicator:checked { background: #37b24d; border: 1px solid "
      "#2b8a3e; }");

  m_presetsCombo = new QComboBox(this);
  m_presetsCombo->setFixedHeight(26);
  m_presetsCombo->setStyleSheet(
      "QComboBox { background: rgba(255,255,255,0.75); border: 1px solid "
      "rgba(0,0,0,0.08); border-radius: 13px; padding: 2px 12px; font-size: "
      "12px; color: #1d1d1f; }"
      "QComboBox::drop-down { border: none; width: 20px; }"
      "QComboBox::down-arrow { image: none; width: 0px; height: 0px; }" );

  m_deletePresetBtn = new QPushButton("🗑", this);
  m_deletePresetBtn->setFixedSize(26, 26);
  m_deletePresetBtn->setToolTip("Delete selected user preset");
  m_deletePresetBtn->setCursor(Qt::PointingHandCursor);
  m_deletePresetBtn->setStyleSheet(
      "QPushButton { background: rgba(255,255,255,0.65); border-radius: 13px; "
      "border: none; font-size: 12px; }"
      "QPushButton:hover { background: rgba(224, 49, 49, 0.18); }"
      "QPushButton:disabled { opacity: 0.35; }");

  presetRow1->addWidget(userPresetsLbl);
  presetRow1->addWidget(m_userPresetToggle);
  presetRow1->addWidget(m_presetsCombo, 1);
  presetRow1->addWidget(m_deletePresetBtn);
  rootLayout->addLayout(presetRow1);

  // Переключатель Light / Dark mode
  auto *presetRow2 = new QHBoxLayout();
  presetRow2->setSpacing(8);

  auto *lightDarkLbl = new QLabel("Light/Dark mode", this);
  lightDarkLbl->setStyleSheet(
      "font-size: 13px; color: #5c6066; background: transparent;");

  m_darkModeToggle = new QCheckBox(this);
  m_darkModeToggle->setCursor(Qt::PointingHandCursor);
  m_darkModeToggle->setStyleSheet(
      "QCheckBox::indicator { width: 34px; height: 18px; border-radius: 9px; "
      "background: rgba(255,255,255,0.8); border: 1px solid #ced4da; }"
      "QCheckBox::indicator:checked { background: #4c6ef5; border: 1px solid "
      "#3b5bdb; }");

  presetRow2->addWidget(lightDarkLbl);
  presetRow2->addWidget(m_darkModeToggle);
  presetRow2->addStretch();
  rootLayout->addLayout(presetRow2);

  // 3. Прокручиваемая область для 6 карточек RGBA
  auto *scrollArea = new QScrollArea(this);
  scrollArea->setWidgetResizable(true);
  scrollArea->setFrameShape(QFrame::NoFrame);
  scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  scrollArea->setStyleSheet(
      "QScrollArea { background: transparent; }"
      "QScrollBar:vertical { width: 5px; background: transparent; margin: 2px "
      "0; }"
      "QScrollBar::handle:vertical { background: rgba(0,0,0,0.22); "
      "border-radius: 2px; min-height: 24px; }"
      "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: "
      "0px; }");

  auto *scrollContent = new QWidget(scrollArea);
  scrollContent->setStyleSheet("background: transparent;");
  auto *cardsLayout = new QVBoxLayout(scrollContent);
  cardsLayout->setContentsMargins(0, 2, 4, 2);
  cardsLayout->setSpacing(10);

  cardsLayout->addWidget(buildColorCard("Header", ThemeManager::Header));
  cardsLayout->addWidget(buildColorCard("Status bar", ThemeManager::StatusBar));
  cardsLayout->addWidget(
      buildColorCard("Navigation", ThemeManager::Navigation));
  cardsLayout->addWidget(buildColorCard("Workspace", ThemeManager::Workspace));
  cardsLayout->addWidget(buildColorCard("Contour", ThemeManager::Contour));
  cardsLayout->addWidget(
      buildColorCard("Background", ThemeManager::Background));

  scrollArea->setWidget(scrollContent);
  rootLayout->addWidget(scrollArea, 1);

  // 4. Нижняя панель сохранения пресета: Name preset + Save
  auto *bottomRow = new QHBoxLayout();
  bottomRow->setSpacing(8);

  m_presetNameEdit = new QLineEdit(this);
  m_presetNameEdit->setPlaceholderText("Name preset");
  m_presetNameEdit->setFixedHeight(30);
  m_presetNameEdit->setStyleSheet(
      "QLineEdit { background: rgba(255,255,255,0.78); border: 1px solid "
      "rgba(0,0,0,0.08); border-radius: 10px; padding: 0 12px; font-size: "
      "12px; color: #1d1d1f; }"
      "QLineEdit:focus { border: 1px solid #4c6ef5; background: "
      "rgba(255,255,255,0.95); }");

  m_saveBtn = new QPushButton("Save", this);
  m_saveBtn->setFixedSize(68, 30);
  m_saveBtn->setCursor(Qt::PointingHandCursor);
  m_saveBtn->setStyleSheet(
      "QPushButton { background: rgba(255,255,255,0.85); border: 1px solid "
      "rgba(0,0,0,0.08); border-radius: 10px; font-size: 12px; font-weight: "
      "600; color: #1d1d1f; }"
      "QPushButton:hover { background: #ffffff; }"
      "QPushButton:pressed { background: #e9ecef; }");

  bottomRow->addWidget(m_presetNameEdit, 1);
  bottomRow->addWidget(m_saveBtn);
  rootLayout->addLayout(bottomRow);

  // Подключаем логику к ThemeManager
  ThemeManager *tm = ThemeManager::instance();

  connect(m_userPresetToggle, &QCheckBox::toggled, this,
          [this, tm](bool checked) {
            if (m_updatingUi)
              return;
            tm->setUserPresetsEnabled(checked);
            syncUiFromTheme();
          });

  connect(m_darkModeToggle, &QCheckBox::toggled, this,
          [this, tm](bool checked) {
            if (m_updatingUi)
              return;
            tm->setDarkMode(checked);
            syncUiFromTheme();
          });

  connect(m_presetsCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
          this, [this, tm](int idx) {
            if (m_updatingUi || idx < 0)
              return;
            QString name = m_presetsCombo->itemText(idx);
            tm->applyPreset(name);
            syncUiFromTheme();
          });

  connect(m_saveBtn, &QPushButton::clicked, this, [this, tm]() {
    QString name = m_presetNameEdit->text().trimmed();
    if (name.isEmpty())
      return;
    tm->saveUserPreset(name);
    m_presetNameEdit->clear();
    rebuildPresetsCombo();
    syncUiFromTheme();
  });

  connect(m_deletePresetBtn, &QPushButton::clicked, this, [this, tm]() {
    QString name = m_presetsCombo->currentText();
    tm->deleteUserPreset(name);
    rebuildPresetsCombo();
    syncUiFromTheme();
  });

  rebuildPresetsCombo();
  syncUiFromTheme();
}

QWidget *SettingsDialog::buildColorCard(const QString &title,
                                        ThemeManager::ColorRole role) {
  auto *container = new QWidget(this);
  auto *vLay = new QVBoxLayout(container);
  vLay->setContentsMargins(0, 0, 0, 0);
  vLay->setSpacing(6);

  // Плашка-заголовок с мини-индикатором цвета
  auto *pillRow = new QHBoxLayout();
  auto *pill = new QWidget(container);
  pill->setFixedHeight(24);
  pill->setStyleSheet(
      "background: rgba(255,255,255,0.75); border-radius: 10px;");
  auto *pillLay = new QHBoxLayout(pill);
  pillLay->setContentsMargins(12, 0, 12, 0);
  pillLay->setSpacing(6);

  auto *dot = new QWidget(pill);
  dot->setFixedSize(10, 10);

  auto *lbl = new QLabel(title, pill);
  lbl->setStyleSheet("font-size: 12px; font-weight: 600; color: #1d1d1f; "
                     "background: transparent;");

  pillLay->addWidget(dot);
  pillLay->addWidget(lbl);

  pillRow->addStretch();
  pillRow->addWidget(pill);
  pillRow->addStretch();
  vLay->addLayout(pillRow);

  // Серая полупрозрачная карточка со слайдерами RGBA
  auto *card = new QWidget(container);
  card->setStyleSheet(
      "background: rgba(110, 114, 122, 0.58); border-radius: 14px;");
  auto *grid = new QGridLayout(card);
  grid->setContentsMargins(14, 10, 14, 10);
  grid->setVerticalSpacing(6);
  grid->setHorizontalSpacing(10);

  const QString sliderQss =
      "QSlider::groove:horizontal { height: 4px; background: "
      "rgba(255,255,255,0.72); border-radius: 2px; }"
      "QSlider::handle:horizontal { background: #1d1d1f; width: 10px; height: "
      "10px; margin: -3px 0; border-radius: 5px; }";

  const QString labelQss = "font-size: 12px; font-weight: 500; color: #111214; "
                           "background: transparent;";

  auto makeSlider = [&]() {
    auto *s = new QSlider(Qt::Horizontal, card);
    s->setRange(0, 255);
    s->setStyleSheet(sliderQss);
    return s;
  };

  const QStringList rowNames = {"Red", "Green", "Blue", "Transparency"};
  QVector<QSlider *> sliders;

  for (int i = 0; i < 4; ++i) {
    auto *rLbl = new QLabel(rowNames.at(i), card);
    rLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    rLbl->setMinimumWidth(82);
    rLbl->setStyleSheet(labelQss);

    QSlider *s = makeSlider();
    sliders.append(s);
    grid->addWidget(rLbl, i, 0);
    grid->addWidget(s, i, 1);
  }

  QSlider *rS = sliders.at(0);
  QSlider *gS = sliders.at(1);
  QSlider *bS = sliders.at(2);
  QSlider *aS = sliders.at(3);

  ColorCardWidgets cw;
  cw.role = role;
  cw.previewDot = dot;
  cw.rSlider = rS;
  cw.gSlider = gS;
  cw.bSlider = bS;
  cw.aSlider = aS;
  m_cards.append(cw);

  auto onSliderChanged = [this, role, dot, rS, gS, bS, aS]() {
    if (m_updatingUi)
      return;
    QColor c(rS->value(), gS->value(), bS->value(), aS->value());
    dot->setStyleSheet(QString("background: rgba(%1,%2,%3,%4); border-radius: "
                               "5px; border: 1px solid rgba(0,0,0,0.25);")
                           .arg(c.red())
                           .arg(c.green())
                           .arg(c.blue())
                           .arg(c.alpha()));
    ThemeManager::instance()->setRoleColor(role, c);
  };

  for (QSlider *s : sliders) {
    connect(s, &QSlider::valueChanged, this, onSliderChanged);
  }

  vLay->addWidget(card);
  return container;
}

void SettingsDialog::rebuildPresetsCombo() {
  m_updatingUi = true;
  m_presetsCombo->clear();
  m_presetsCombo->addItem("Light");
  m_presetsCombo->addItem("Dark");
  for (const QString &uName : ThemeManager::instance()->userPresetNames()) {
    m_presetsCombo->addItem(uName);
  }
  m_updatingUi = false;
}
void SettingsDialog::syncUiFromTheme() {
  m_updatingUi = true;
  ThemeManager *tm = ThemeManager::instance();
  m_userPresetToggle->setChecked(tm->isUserPresetsEnabled());
  m_darkModeToggle->setChecked(tm->isDarkMode());
  int idx = m_presetsCombo->findText(tm->currentPresetName());
  if (idx >= 0) {
    m_presetsCombo->setCurrentIndex(idx);
  }
  m_deletePresetBtn->setEnabled(!tm->isBuiltInPreset(tm->currentPresetName()));
  for (const auto &cw : m_cards) {
    QColor c = tm->roleColor(cw.role);
    cw.rSlider->setValue(c.red());
    cw.gSlider->setValue(c.green());
    cw.bSlider->setValue(c.blue());
    cw.aSlider->setValue(c.alpha());
    cw.previewDot->setStyleSheet(
        QString("background: rgba(%1,%2,%3,%4); border-radius: 5px; border: "
                "1px solid rgba(0,0,0,0.25);")
            .arg(c.red())
            .arg(c.green())
            .arg(c.blue())
            .arg(c.alpha()));
  }
  m_updatingUi = false;
}
void SettingsDialog::showEvent(QShowEvent *event) {
  QWidget::showEvent(event);
  PlatformHelper::enableGlassBlur(this);
}
void SettingsDialog::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, true);
  QPainterPath path;
  path.addRoundedRect(rect().adjusted(1, 1, -1, -1), 16, 16);
  p.fillPath(path, QColor(225, 228, 234, 195));
  p.setPen(QPen(QColor(255, 255, 255, 160), 1.2));
  p.drawPath(path);
}
void SettingsDialog::mousePressEvent(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton && event->pos().y() <= 44) {
    m_dragging = true;
    m_dragOffset = event->globalPos() - frameGeometry().topLeft();
    event->accept();
  }
}
void SettingsDialog::mouseMoveEvent(QMouseEvent *event) {
  if (m_dragging && (event->buttons() & Qt::LeftButton)) {
    move(event->globalPos() - m_dragOffset);
    event->accept();
  }
}
void SettingsDialog::mouseReleaseEvent(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton) {
    m_dragging = false;
  }
}
