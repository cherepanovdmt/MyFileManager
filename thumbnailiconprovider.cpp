#include "thumbnailiconprovider.h"
#include <QImageReader>
#include <QPixmap>
#include <QPainter>
#include <QThreadPool>
#include <QRunnable>
#include <QMetaObject>
#include <QDateTime>
#include <QHash>
#include <QSet>
#include <QDir>
#include <QStorageInfo>
#include <QStandardPaths>

namespace {

// Собирает чёткую квадратную иконку с сохранением пропорций (без растягивания в Qt 5.14)
QIcon makeSquareResourceIcon(const QString &resPath)
{
    QIcon icon;
    QPixmap src(resPath);
    if (!src.isNull()) {
        const int sizes[] = {16, 20, 24, 32, 48, 64, 96, 128};
        for (int sz : sizes) {
            QPixmap canvas(sz, sz);
            canvas.fill(Qt::transparent);
            QPixmap scaled = src.scaled(sz, sz, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            QPainter p(&canvas);
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            p.drawPixmap((sz - scaled.width()) / 2, (sz - scaled.height()) / 2, scaled);
            icon.addPixmap(canvas);
        }
    }
    return icon;
}

// Кэширует иконку из :/icons/icons/<name>.png в памяти (создаётся 1 раз на всю программу)
QIcon cachedResIcon(const QString &iconName)
{
    static QHash<QString, QIcon> s_resIcons;
    auto it = s_resIcons.constFind(iconName);
    if (it != s_resIcons.constEnd()) {
        return it.value();
    }
    QIcon built = makeSquareResourceIcon(QString(":/icons/icons/%1.png").arg(iconName));
    s_resIcons.insert(iconName, built);
    return built;
}

class ThumbnailTask : public QRunnable
{
public:
    ThumbnailTask(const QString &path, const QString &cacheKey, std::function<void(const QString&, const QString&, const QImage&)> onDone)
        : m_path(path), m_cacheKey(cacheKey), m_onDone(std::move(onDone))
    {
        setAutoDelete(true);
    }

    void run() override
    {
        QImageReader reader(m_path);
        reader.setAutoTransform(true);
        if (!reader.canRead()) {
            m_onDone(m_path, m_cacheKey, QImage());
            return;
        }
        QSize origSize = reader.size();
        if (origSize.isValid()) {
            reader.setScaledSize(origSize.scaled(64, 64, Qt::KeepAspectRatio));
        }
        QImage img = reader.read();
        if (!img.isNull() && (img.width() > 64 || img.height() > 64)) {
            img = img.scaled(64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        m_onDone(m_path, m_cacheKey, img);
    }

private:
    QString m_path;
    QString m_cacheKey;
    std::function<void(const QString&, const QString&, const QImage&)> m_onDone;
};

} // namespace

ThumbnailIconProvider::ThumbnailIconProvider(QObject *parent)
    : QObject(parent),
      m_cache(150)
{
}

void ThumbnailIconProvider::setActivePath(const QString &path)
{
    QMutexLocker locker(&m_mutex);
    m_activeDir = path;
}

QIcon ThumbnailIconProvider::icon(IconType type) const
{
    switch (type) {
    case Folder: {
        QIcon ic = cachedResIcon("folder");
        if (!ic.isNull()) return ic;
        break;
    }
    case Drive: {
        QIcon ic = cachedResIcon("drive");
        if (!ic.isNull()) return ic;
        break;
    }
    case Desktop: {
        QIcon ic = cachedResIcon("desktop");
        if (!ic.isNull()) return ic;
        break;
    }
    default:
        break;
    }
    return QFileIconProvider::icon(type);
}

QIcon ThumbnailIconProvider::icon(const QFileInfo &info) const
{
    QFileInfo fi(info.absoluteFilePath());
    const QString filePath = fi.absoluteFilePath();
    const QString cleanPath = QDir::cleanPath(filePath);

    // 1. Корни дисков (C:/, D:/, флешки, CD/DVD)
    if (fi.isRoot()) {
        QStorageInfo storage(filePath);
        if (storage.isValid() && storage.isReady()) {
            const QString fs = QString::fromLatin1(storage.fileSystemType()).toLower();
            if (fs.contains("fat") || fs.contains("exfat")) {
                QIcon usbIcon = cachedResIcon("drive-usb");
                if (!usbIcon.isNull()) return usbIcon;
            }
            if (fs.contains("cdfs") || fs.contains("udf")) {
                QIcon optIcon = cachedResIcon("drive-optical");
                if (!optIcon.isNull()) return optIcon;
            }
        }
        QIcon driveIcon = cachedResIcon("drive");
        if (!driveIcon.isNull()) return driveIcon;
        return QFileIconProvider::icon(QFileIconProvider::Drive);
    }

    // 2. Папки (Домашняя, Рабочий стол, Загрузки и обычные папки)
    if (fi.isDir()) {
        const QString homePath = QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::HomeLocation));
        if (!homePath.isEmpty() && cleanPath.compare(homePath, Qt::CaseInsensitive) == 0) {
            QIcon homeIcon = cachedResIcon("folder_home");
            if (!homeIcon.isNull()) return homeIcon;
        }
        const QString dlPath = QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
        if (!dlPath.isEmpty() && cleanPath.compare(dlPath, Qt::CaseInsensitive) == 0) {
            QIcon dlIcon = cachedResIcon("folder_download");
            if (!dlIcon.isNull()) return dlIcon;
        }
        const QString deskPath = QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation));
        if (!deskPath.isEmpty() && cleanPath.compare(deskPath, Qt::CaseInsensitive) == 0) {
            QIcon deskIcon = cachedResIcon("desktop");
            if (!deskIcon.isNull()) return deskIcon;
        }
        return icon(QFileIconProvider::Folder);
    }

    const QString suffix = fi.suffix().toLower();

    // 3. Миниатюры изображений (асинхронно через QCache)
    static const QSet<QString> imageExts = {
        "png", "jpg", "jpeg", "bmp", "gif", "webp", "ico"
    };

    if (imageExts.contains(suffix) && fi.size() > 0 && fi.size() <= 25 * 1024 * 1024) {
        const QString cacheKey = filePath + "_" + QString::number(fi.lastModified().toMSecsSinceEpoch());
        {
            QMutexLocker locker(&m_mutex);
            if (QIcon *cached = m_cache.object(cacheKey)) {
                return *cached;
            }
            if (!m_inFlight.contains(cacheKey)) {
                m_inFlight.insert(cacheKey);
                auto *self = const_cast<ThumbnailIconProvider*>(this);
                auto *task = new ThumbnailTask(filePath, cacheKey, [self](const QString &path, const QString &key, const QImage &img) {
                    QMetaObject::invokeMethod(self, [self, path, key, img]() {
                        bool success = false;
                        {
                            QMutexLocker locker(&self->m_mutex);
                            if (!img.isNull()) {
                                QIcon readyIcon(QPixmap::fromImage(img));
                                self->m_cache.insert(key, new QIcon(readyIcon));
                                success = true;
                            }
                            self->m_inFlight.remove(key);
                        }
                        if (success) {
                            emit self->thumbnailReady(path);
                        }
                    }, Qt::QueuedConnection);
                });
                QThreadPool::globalInstance()->start(task);
            }
        }
        // Заглушка на время фоновой генерации превью
        QIcon placeholder = cachedResIcon("gimp");
        if (!placeholder.isNull()) return placeholder;
    }

    // 4. Точный маппинг расширений на иконки из вашего resources.qrc
    static const QHash<QString, QString> extToRes = {
        {"doc", "WINWORD"}, {"docx", "WINWORD"}, {"rtf", "WINWORD"},
        {"xls", "EXCEL"},   {"xlsx", "EXCEL"},   {"csv", "EXCEL"},
        {"zip", "7zipa"},   {"rar", "7zipa"},    {"7z", "7zipa"}, {"tar", "7zipa"}, {"gz", "7zipa"},
        {"psd", "AdobePhotoshop"},
        {"xcf", "gimp"},
        {"ai", "AdobeIllustrator"},
        {"indd", "AdobeIndesign"},
        {"prproj", "AdobePremierePro"},
        {"aep", "AdobeAfterEffects"},
        {"swf", "AdobeFlash"}, {"fla", "AdobeFlash"},
        {"py", "py"}, {"pyw", "py"},
        {"bat", "term"}, {"cmd", "term"}, {"ps1", "term"}, {"sh", "term"},
        {"html", "chrome-browser"}, {"htm", "chrome-browser"}, {"url", "chrome-browser"},
        {"mp3", "spoty"}, {"flac", "spoty"}, {"wav", "spoty"}, {"ogg", "spoty"}
    };

    auto extIt = extToRes.constFind(suffix);
    if (extIt != extToRes.constEnd()) {
        QIcon resIcon = cachedResIcon(extIt.value());
        if (!resIcon.isNull()) {
            return resIcon;
        }
    }

    // 5. Для всех остальных файлов — лёгкая иконка floppy.png из ресурсов
    QIcon fallbackIcon = cachedResIcon("floppy");
    if (!fallbackIcon.isNull()) {
        return fallbackIcon;
    }

    return QFileIconProvider::icon(fi);
}
