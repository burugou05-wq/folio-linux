#include "storage/ThumbnailCache.hpp"

#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QMutexLocker>
#include <QRunnable>
#include <QUrl>

#include <cstring>

#ifdef FOLIO_HAS_EXIV2
#include <exiv2/exiv2.hpp>
#endif

#ifdef FOLIO_HAS_LIBHEIF
#include <libheif/heif.h>
#endif

namespace folio {

namespace {

bool isHeifExtension(const QString& filePath) {
    const QString ext = QFileInfo(filePath).suffix().toLower();
    return ext == QStringLiteral("heic") || ext == QStringLiteral("heif") || ext == QStringLiteral("hif");
}

QImage decodeHeifFallback(const QString& filePath) {
#ifdef FOLIO_HAS_LIBHEIF
    heif_context* ctx = heif_context_alloc();
    if (!ctx) return {};

    const QByteArray pathUtf8 = QFile::encodeName(filePath);
    heif_error err = heif_context_read_from_file(ctx, pathUtf8.constData(), nullptr);
    if (err.code != heif_error_Ok) {
        heif_context_free(ctx);
        return {};
    }

    heif_image_handle* handle = nullptr;
    err = heif_context_get_primary_image_handle(ctx, &handle);
    if (err.code != heif_error_Ok || !handle) {
        heif_context_free(ctx);
        return {};
    }

    heif_image* himg = nullptr;
    err = heif_decode_image(handle, &himg, heif_colorspace_RGB, heif_chroma_interleaved_RGBA, nullptr);
    QImage result;
    if (err.code == heif_error_Ok && himg) {
        const int width = heif_image_get_width(himg, heif_channel_interleaved);
        const int height = heif_image_get_height(himg, heif_channel_interleaved);
        int stride = 0;
        const uint8_t* data = heif_image_get_plane_readonly(himg, heif_channel_interleaved, &stride);
        if (data && width > 0 && height > 0) {
            result = QImage(width, height, QImage::Format_RGBA8888);
            for (int y = 0; y < height; ++y) {
                std::memcpy(result.scanLine(y), data + y * stride, static_cast<size_t>(width) * 4);
            }
        }
        heif_image_release(himg);
    }

    heif_image_handle_release(handle);
    heif_context_free(ctx);
    return result;
#else
    Q_UNUSED(filePath)
    return {};
#endif
}

QSize scaledFit(const QSize& orig, int maxEdge) {
    if (maxEdge <= 0 || !orig.isValid() || orig.isEmpty()) {
        return orig;
    }
    const int w = orig.width();
    const int h = orig.height();
    if (w <= maxEdge && h <= maxEdge) {
        return orig;
    }
    return orig.scaled(maxEdge, maxEdge, Qt::KeepAspectRatio);
}

} // namespace

ThumbnailCache& ThumbnailCache::shared() {
    static ThumbnailCache instance;
    return instance;
}

ThumbnailCache::ThumbnailCache() {
    m_cache.setMaxCost(MaxCostBytes);
}

QSize ThumbnailCache::readPixelDimensions(const QString& filePath) {
    if (filePath.isEmpty() || !QFileInfo::exists(filePath)) {
        return {0, 0};
    }

    QImageReader reader(filePath);
    reader.setAutoTransform(true);
    QSize sz = reader.size();
    if (sz.isValid() && !sz.isEmpty()) {
        if ((reader.transformation() & QImageIOHandler::TransformationRotate90) != 0) {
            sz.transpose();
        }
        return sz;
    }

#ifdef FOLIO_HAS_LIBHEIF
    if (isHeifExtension(filePath)) {
        heif_context* ctx = heif_context_alloc();
        if (ctx) {
            const QByteArray pathUtf8 = QFile::encodeName(filePath);
            if (heif_context_read_from_file(ctx, pathUtf8.constData(), nullptr).code == heif_error_Ok) {
                heif_image_handle* handle = nullptr;
                if (heif_context_get_primary_image_handle(ctx, &handle).code == heif_error_Ok && handle) {
                    const int w = heif_image_handle_get_width(handle);
                    const int h = heif_image_handle_get_height(handle);
                    heif_image_handle_release(handle);
                    heif_context_free(ctx);
                    if (w > 0 && h > 0) return {w, h};
                }
            }
            heif_context_free(ctx);
        }
    }
#endif

#ifdef FOLIO_HAS_EXIV2
    try {
        auto image = Exiv2::ImageFactory::open(filePath.toStdString());
        if (image) {
            image->readMetadata();
            int w = image->pixelWidth();
            int h = image->pixelHeight();
            const auto& exif = image->exifData();
            auto orientIt = exif.findKey(Exiv2::ExifKey("Exif.Image.Orientation"));
            if (orientIt != exif.end() && orientIt->count() > 0) {
                const long orient = orientIt->toInt64();
                if (orient >= 5 && orient <= 8) {
                    std::swap(w, h);
                }
            }
            if (w > 0 && h > 0) {
                return {w, h};
            }
        }
    } catch (...) {
    }
#endif

    const QImage full = decodeImage(filePath, 0);
    return full.isNull() ? QSize(0, 0) : full.size();
}

QImage ThumbnailCache::decodeImage(const QString& filePath, int maxPixelSize) {
    if (filePath.isEmpty() || !QFileInfo::exists(filePath)) {
        return {};
    }

    QImageReader reader(filePath);
    reader.setAutoTransform(true);
    reader.setAllocationLimit(512); // Allow high-res illustration canvases up to 512 MiB

    QSize origSize = reader.size();
    if (origSize.isValid() && !origSize.isEmpty()) {
        const bool transposed = (reader.transformation() & QImageIOHandler::TransformationRotate90) != 0;
        if (transposed) {
            origSize.transpose();
        }
        const int targetMax = maxPixelSize > 0 ? maxPixelSize : 4096;
        const QSize targetSize = scaledFit(origSize, targetMax);
        if (targetSize != origSize && targetSize.isValid() && !targetSize.isEmpty()) {
            // QImageReader::setScaledSize expects pre-transform coordinates
            QSize preTransform = targetSize;
            if (transposed) {
                preTransform.transpose();
            }
            reader.setScaledSize(preTransform);
        }
    }

    QImage img = reader.read();
    if (!img.isNull()) {
        if (maxPixelSize > 0 && (img.width() > maxPixelSize || img.height() > maxPixelSize)) {
            img = img.scaled(maxPixelSize, maxPixelSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        return img;
    }

    if (isHeifExtension(filePath)) {
        QImage heifImg = decodeHeifFallback(filePath);
        if (!heifImg.isNull() && maxPixelSize > 0
            && (heifImg.width() > maxPixelSize || heifImg.height() > maxPixelSize)) {
            heifImg = heifImg.scaled(maxPixelSize, maxPixelSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        return heifImg;
    }

    return {};
}

QImage ThumbnailCache::getThumbnailSync(const QString& filePath, int maxPixelSize) {
    const QFileInfo fi(filePath);
    if (!fi.exists()) {
        return {};
    }
    const qint64 mtime = fi.lastModified().toMSecsSinceEpoch();
    const QString key = QStringLiteral("%1|%2|%3").arg(filePath).arg(maxPixelSize).arg(mtime);

    {
        QMutexLocker locker(&m_mutex);
        if (QImage* cached = m_cache.object(key)) {
            return *cached;
        }
    }

    QImage decoded = decodeImage(filePath, maxPixelSize);
    if (decoded.isNull()) {
        return {};
    }

    const int costBytes = qMax(1, static_cast<int>(decoded.sizeInBytes()));
    const int minCostForCountCap = MaxCostBytes / MaxItems;
    const int effectiveCost = qMax(costBytes, minCostForCountCap);

    QMutexLocker locker(&m_mutex);
    m_cache.insert(key, new QImage(decoded), effectiveCost);
    return decoded;
}

void ThumbnailCache::invalidatePath(const QString& filePath) {
    QMutexLocker locker(&m_mutex);
    const QStringList keys = m_cache.keys();
    for (const QString& k : keys) {
        if (k.startsWith(filePath + QLatin1Char('|'))) {
            m_cache.remove(k);
        }
    }
}

void ThumbnailCache::clear() {
    QMutexLocker locker(&m_mutex);
    m_cache.clear();
}

namespace {

class AsyncImageResponse : public QQuickImageResponse {
public:
    AsyncImageResponse(QString filePath, int maxPixelSize, bool cacheThumb)
        : m_filePath(std::move(filePath))
        , m_maxPixelSize(maxPixelSize)
        , m_cacheThumb(cacheThumb) {}

    QQuickTextureFactory* textureFactory() const override {
        return QQuickTextureFactory::textureFactoryForImage(m_image);
    }

    void runDecode() {
        if (m_cacheThumb) {
            m_image = ThumbnailCache::shared().getThumbnailSync(m_filePath, m_maxPixelSize);
        } else {
            m_image = ThumbnailCache::decodeImage(m_filePath, m_maxPixelSize);
        }
        emit finished();
    }

private:
    QString m_filePath;
    int m_maxPixelSize;
    bool m_cacheThumb;
    QImage m_image;
};

class DecodeTask : public QRunnable {
public:
    explicit DecodeTask(AsyncImageResponse* response) : m_response(response) {
        setAutoDelete(true);
    }

    void run() override {
        m_response->runDecode();
    }

private:
    AsyncImageResponse* m_response;
};

} // namespace

FolioImageProvider::FolioImageProvider() {
    m_pool.setMaxThreadCount(qBound(2, QThread::idealThreadCount(), 6));
}

QQuickImageResponse* FolioImageProvider::requestImageResponse(const QString& id, const QSize& requestedSize) {
    // Expected id format:
    //   thumb/<maxPixelSize>/<percent-encoded-local-path>
    //   full/<percent-encoded-local-path>
    QString filePath;
    int maxPixelSize = 520;
    bool cacheThumb = true;

    if (id.startsWith(QStringLiteral("thumb/"))) {
        const QString rest = id.mid(6);
        const int slash = rest.indexOf(QLatin1Char('/'));
        if (slash > 0) {
            bool ok = false;
            const int parsedSize = rest.left(slash).toInt(&ok);
            if (ok && parsedSize > 0) maxPixelSize = parsedSize;
            filePath = QUrl::fromPercentEncoding(rest.mid(slash + 1).toUtf8());
        }
    } else if (id.startsWith(QStringLiteral("full/"))) {
        cacheThumb = false;
        maxPixelSize = 4096;
        filePath = QUrl::fromPercentEncoding(id.mid(5).toUtf8());
    } else {
        filePath = QUrl::fromPercentEncoding(id.toUtf8());
    }

    if (requestedSize.width() > 0 || requestedSize.height() > 0) {
        const int reqMax = qMax(requestedSize.width(), requestedSize.height());
        if (reqMax > 0 && (!cacheThumb || reqMax < maxPixelSize)) {
            maxPixelSize = qMin(reqMax, 4096);
        }
    }

    auto* response = new AsyncImageResponse(filePath, maxPixelSize, cacheThumb);
    m_pool.start(new DecodeTask(response));
    return response;
}

} // namespace folio
