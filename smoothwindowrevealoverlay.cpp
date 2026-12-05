#include "smoothwindowrevealoverlay.h"
#include "Theme.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>

SmoothWindowRevealOverlay::SmoothWindowRevealOverlay(
    const QRect &cardStartRect, const QRect &winEndRect, const QString &title)
    : QWidget(nullptr, Qt::Window | Qt::FramelessWindowHint |
                           Qt::WindowStaysOnTopHint |
                           Qt::WindowTransparentForInput),
      m_startRect(cardStartRect.translated(-winEndRect.topLeft())),
      m_endRect(QRect(QPoint(0, 0), winEndRect.size())), m_title(title),
      m_folderIcon(":/icons/icons/folder.png") {
  setAttribute(Qt::WA_TranslucentBackground);
  setAttribute(Qt::WA_ShowWithoutActivating);
  setAttribute(Qt::WA_TransparentForMouseEvents);
  setGeometry(winEndRect);
}

void SmoothWindowRevealOverlay::setProgress(qreal t) {
  m_progress = t;
  update();
}

void SmoothWindowRevealOverlay::setOverlayOpacity(qreal alpha) {
  m_overlayOpacity = qBound(0.0, alpha, 1.0);
  update();
}

void SmoothWindowRevealOverlay::printPerfSummary() const {
#ifdef FILEPANE_PERF_LOG
  if (m_frameCount == 0)
    return;
  double avgUs = (m_totalPaintNsec / 1000.0) / m_frameCount;
  double avgMs = avgUs / 1000.0;
  qDebug().nospace() << "[PERF Overlay] Кадров: " << m_frameCount
                     << " | Средний кадр: " << QString::number(avgUs, 'f', 1)
                     << " мкс (" << QString::number(avgMs, 'f', 2)
                     << " мс) | Запас по CPU: ~"
                     << qRound(1000.0 / qMax(0.01, avgMs)) << " FPS";
#endif
}

void SmoothWindowRevealOverlay::paintEvent(QPaintEvent *) {
#ifdef FILEPANE_PERF_LOG
  QElapsedTimer frameTimer;
  frameTimer.start();
#endif
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, true);
  p.setOpacity(m_overlayOpacity);

  auto lerp = [](int a, int b, qreal k) { return qRound(a + (b - a) * k); };
  QRect cur(lerp(m_startRect.x(), m_endRect.x(), m_progress),
            lerp(m_startRect.y(), m_endRect.y(), m_progress),
            lerp(m_startRect.width(), m_endRect.width(), m_progress),
            lerp(m_startRect.height(), m_endRect.height(), m_progress));

  const int ox = cur.x();
  const int oy = cur.y();
  const int w = cur.width();
  const int h = cur.height();

  // 1. Внешний стеклянный фон окна (#0F0F0F 21%)
  QPainterPath winPath;
  winPath.addRoundedRect(ox, oy, w, h, Theme::kCardRadius, Theme::kCardRadius);
  p.fillPath(winPath, QColor(15, 15, 15, qRound(54 * m_progress)));

  // 2. Верхний и нижний бары
  int barH = lerp(0, Theme::kTopBarHeight, m_progress);
  if (barH > 2) {
    p.fillRect(ox, oy, w, barH,
               QColor(184, 184, 184, qRound(230 * m_progress)));
    p.fillRect(ox, oy + h - barH, w, barH,
               QColor(184, 184, 184, qRound(230 * m_progress)));
  }

  // 3. Левый бар
  int topPad = barH + lerp(0, Theme::kOuterMargin, m_progress);
  int bottomPad = barH + lerp(0, Theme::kOuterMargin, m_progress);
  int leftPad = lerp(0, Theme::kOuterMargin, m_progress);
  int treeW = lerp(0, Theme::kDefaultTreeWidth, m_progress);

  if (treeW > 8) {
    QPainterPath treePath;
    treePath.addRoundedRect(ox + leftPad, oy + topPad, treeW,
                            qMax(10, h - topPad - bottomPad),
                            Theme::kCardRadius, Theme::kCardRadius);
    p.fillPath(treePath, QColor(184, 184, 184, qRound(230 * m_progress)));
  }

  // 4. Сама карточка папки (#B8B8B8 90%, радиус 12)
  int cardLeft =
      (treeW > 0)
          ? (ox + leftPad + treeW + lerp(0, Theme::kPaneSpacing, m_progress))
          : ox;
  int cardTop =
      oy + topPad +
      lerp(0, Theme::kBreadcrumbHeight + Theme::kOuterMargin, m_progress);
  int cardRight = ox + w - lerp(0, Theme::kOuterMargin, m_progress);
  int cardBottom = oy + h - bottomPad;
  QRect cardRect(cardLeft, cardTop, qMax(40, cardRight - cardLeft),
                 qMax(40, cardBottom - cardTop));

  QPainterPath cardPath;
  cardPath.addRoundedRect(cardRect, Theme::kCardRadius, Theme::kCardRadius);
  p.fillPath(cardPath, Theme::surfaceColor());

  p.setPen(QColor("#1C1C1E"));
  p.setFont(QFont("Segoe UI", 9, QFont::Medium));
  p.drawText(
      QRect(cardRect.left() + 24, cardRect.top() + 18, cardRect.width() - 48, 20),
      Qt::AlignCenter, m_title);

  if (!m_folderIcon.isNull() && cardRect.height() > 90) {
    int iconSize = 48;
    QRect iconRect(cardRect.center().x() - iconSize / 2,
                   cardRect.top() + 44 +
                       (cardRect.height() - 44 - iconSize) / 2,
                   iconSize, iconSize);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.drawPixmap(iconRect, m_folderIcon);
  }

#ifdef FILEPANE_PERF_LOG
  m_totalPaintNsec += frameTimer.nsecsElapsed();
  m_frameCount++;
#endif

  if (!m_firstFrameEmitted) {
    m_firstFrameEmitted = true;
    if (onFirstFrame) {
      QTimer::singleShot(0, this, onFirstFrame);
    }
  }
}
