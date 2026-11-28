#ifndef THUMBNAILICONPROVIDER_H
#define THUMBNAILICONPROVIDER_H

#include <QObject>
#include <QFileIconProvider>
#include <QCache>
#include <QSet>
#include <QMutex>
#include <QIcon>

class ThumbnailIconProvider : public QObject, public QFileIconProvider
{
    Q_OBJECT
public:
    explicit ThumbnailIconProvider(QObject *parent = nullptr);
    QIcon icon(const QFileInfo &info) const override;
    QIcon icon(IconType type) const override;
    void setActivePath(const QString &path);


signals:
    void thumbnailReady(const QString &filePath) const;

private:
    QString m_activeDir;

    mutable QCache<QString, QIcon> m_cache;
    mutable QSet<QString> m_inFlight;
    mutable QMutex m_mutex;
};

#endif // THUMBNAILICONPROVIDER_H
