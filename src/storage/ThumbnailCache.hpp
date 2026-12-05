#pragma once

#include <QCache>
#include <QImage>
#include <QMutex>
#include <QQuickAsyncImageProvider>
#include <QSize>
#include <QString>
#include <QThreadPool>

namespace folio {

class ThumbnailCache {
public:
    static ThumbnailCache& shared();

    static QImage decodeImage(const QString& filePath, int maxPixelSize = 0);
    static QSize readPixelDimensions(const QString& filePath);

    QImage getThumbnailSync(const QString& filePath, int maxPixelSize);
    void invalidatePath(const QString& filePath);
    void clear();

private:
    ThumbnailCache();
    QMutex m_mutex;
    QCache<QString, QImage> m_cache;
    static constexpr int MaxCostBytes = 96 * 1024 * 1024;
    static constexpr int MaxItems = 400;
};

class FolioImageProvider : public QQuickAsyncImageProvider {
public:
    FolioImageProvider();
    QQuickImageResponse* requestImageResponse(const QString& id, const QSize& requestedSize) override;

private:
    QThreadPool m_pool;
};

} // namespace folio
