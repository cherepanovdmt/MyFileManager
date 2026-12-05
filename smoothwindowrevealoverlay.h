#ifndef SMOOTHWINDOWREVEALOVERLAY_H
#define SMOOTHWINDOWREVEALOVERLAY_H

#include <QWidget>
#include <QPixmap>
#include <QRect>
#include <QString>
#include <functional>

class SmoothWindowRevealOverlay : public QWidget {
public:
  std::function<void()> onFirstFrame;

  SmoothWindowRevealOverlay(const QRect &cardStartRect, const QRect &winEndRect,
                            const QString &title);

  void setProgress(qreal t);
  void setOverlayOpacity(qreal alpha);
  void printPerfSummary() const;

protected:
  void paintEvent(QPaintEvent *event) override;

private:
#ifdef FILEPANE_PERF_LOG
  qint64 m_totalPaintNsec = 0;
  int m_frameCount = 0;
#endif
  bool m_firstFrameEmitted = false;
  QRect m_startRect;
  QRect m_endRect;
  QString m_title;
  qreal m_progress = 0.0;
  qreal m_overlayOpacity = 1.0;
  QPixmap m_folderIcon;
};

#endif // SMOOTHWINDOWREVEALOVERLAY_H
