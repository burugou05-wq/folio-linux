#include "storage/LibraryStorage.hpp"
#include "core/NaturalSort.hpp"
#include "storage/ThumbnailCache.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

namespace folio {

LibraryStorage::LibraryStorage(QString rootDir)
    : m_rootDir(rootDir.isEmpty()
        ? QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)).filePath(QStringLiteral("Folio"))
        : std::move(rootDir))
    , m_cacheStore(QDir(m_rootDir).filePath(QStringLiteral("vision-cache.sqlite")))
    , m_secretStore(m_rootDir) {}

QString LibraryStorage::metadataPath() const {
    return QDir(m_rootDir).filePath(QStringLiteral("library.json"));
}

QString LibraryStorage::visionCachePath() const {
    return QDir(m_rootDir).filePath(QStringLiteral("vision-cache.json"));
}

QString LibraryStorage::visionDatabasePath() const {
    return QDir(m_rootDir).filePath(QStringLiteral("vision-cache.sqlite"));
}

QString LibraryStorage::syncStatePath() const {
    return QDir(m_rootDir).filePath(QStringLiteral("sync-state.json"));
}

QString LibraryStorage::syncConfigPath() const {
    return QDir(m_rootDir).filePath(QStringLiteral("sync-config.json"));
}

QString LibraryStorage::artworksDirectoryPath() const {
    return QDir(m_rootDir).filePath(QStringLiteral("Artworks"));
}

QString LibraryStorage::trashDirectoryPath() const {
    return QDir(m_rootDir).filePath(QStringLiteral("Trash"));
}

QString LibraryStorage::trashMetadataPath() const {
    return QDir(m_rootDir).filePath(QStringLiteral("trash.json"));
}

bool LibraryStorage::ensureDirectories(QString* errorOut) const {
    QDir root;
    if (!root.mkpath(m_rootDir) || !root.mkpath(artworksDirectoryPath())) {
        if (errorOut) {
            *errorOut = QStringLiteral("ライブラリディレクトリを作成できませんでした: %1").arg(m_rootDir);
        }
        return false;
    }
    return true;
}

bool LibraryStorage::writeAtomicJson(
    const QString& filePath,
    const QByteArray& bytes,
    bool restrictPerms,
    QString* errorOut) {
    QDir().mkpath(QFileInfo(filePath).absolutePath());
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        if (errorOut) *errorOut = file.errorString();
        return false;
    }
    if (file.write(bytes) != bytes.size()) {
        if (errorOut) *errorOut = file.errorString();
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        if (errorOut) *errorOut = file.errorString();
        return false;
    }
    if (restrictPerms) {
        QFile::setPermissions(filePath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    }
    return true;
}

QVector<Artwork> LibraryStorage::loadArtworks(QString* errorOut) const {
    if (!ensureDirectories(errorOut)) {
        return {};
    }
    QFile file(metadataPath());
    if (!file.exists()) {
        return {};
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) *errorOut = file.errorString();
        return {};
    }

    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isArray()) {
        if (errorOut) *errorOut = QStringLiteral("library.json の解析に失敗しました: %1").arg(parseErr.errorString());
        return {};
    }

    QVector<Artwork> artworks;
    const QJsonArray arr = doc.array();
    artworks.reserve(arr.size());
    for (const QJsonValue& v : arr) {
        if (v.isObject()) {
            artworks.append(Artwork::fromLocalJson(v.toObject()));
        }
    }

    QMap<QString, VisualAnalysis> sqliteCache = m_cacheStore.loadAllVisualAnalyses();
    for (Artwork& art : artworks) {
        const QString key = FolioUuid::normalize(art.id);
        if (sqliteCache.contains(key)) {
            art.visualAnalysis = sqliteCache.value(key);
        }
    }
    return artworks;
}

bool LibraryStorage::saveMetadataOnly(const QVector<Artwork>& artworks, QString* errorOut) const {
    QJsonArray arr;
    for (const Artwork& art : artworks) {
        arr.append(art.toLocalJson());
    }
    const QByteArray json = QJsonDocument(arr).toJson(QJsonDocument::Indented);
    return writeAtomicJson(metadataPath(), json, false, errorOut);
}

bool LibraryStorage::saveArtworks(const QVector<Artwork>& artworks, QString* errorOut) const {
    if (!ensureDirectories(errorOut)) {
        return false;
    }
    if (!saveMetadataOnly(artworks, errorOut)) {
        return false;
    }
    return m_cacheStore.syncVisualAnalyses(artworks, errorOut);
}

QVector<TrashedArtwork> LibraryStorage::loadTrashedArtworks(QString* errorOut) const {
    QFile file(trashMetadataPath());
    if (!file.exists()) {
        return {};
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) *errorOut = file.errorString();
        return {};
    }
    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isArray()) {
        if (errorOut) *errorOut = parseErr.errorString();
        return {};
    }
    QVector<TrashedArtwork> out;
    const QJsonArray arr = doc.array();
    out.reserve(arr.size());
    for (const QJsonValue& v : arr) {
        if (v.isObject()) {
            if (auto item = TrashedArtwork::fromJson(v.toObject())) {
                out.append(*item);
            }
        }
    }
    return out;
}

bool LibraryStorage::saveTrashedArtworks(const QVector<TrashedArtwork>& items, QString* errorOut) const {
    if (!ensureDirectories(errorOut)) {
        return false;
    }
    QJsonArray arr;
    for (const TrashedArtwork& item : items) {
        arr.append(item.toJson());
    }
    const QByteArray bytes = QJsonDocument(arr).toJson(QJsonDocument::Indented);
    return writeAtomicJson(trashMetadataPath(), bytes, false, errorOut);
}

bool LibraryStorage::saveVisualAnalysis(
    const VisualAnalysis& analysis,
    const QString& artworkId,
    QString* errorOut) const {
    if (!ensureDirectories(errorOut)) {
        return false;
    }
    return m_cacheStore.upsertVisualAnalysis(artworkId, analysis, errorOut);
}

void LibraryStorage::removeVisualAnalysis(const QString& artworkId) const {
    m_cacheStore.removeVisualAnalysis(artworkId);
}

SyncState LibraryStorage::loadSyncState() const {
    QFile file(syncStatePath());
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        SyncState empty;
        empty.deviceId = FolioUuid::create();
        return empty;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        SyncState empty;
        empty.deviceId = FolioUuid::create();
        return empty;
    }
    return SyncState::fromJson(doc.object());
}

bool LibraryStorage::saveSyncState(const SyncState& state, QString* errorOut) const {
    if (!ensureDirectories(errorOut)) {
        return false;
    }
    const QByteArray bytes = QJsonDocument(state.toJson()).toJson(QJsonDocument::Indented);
    return writeAtomicJson(syncStatePath(), bytes, false, errorOut);
}

std::optional<GoogleAuthTokens> LibraryStorage::loadAuthTokens() const {
    const auto raw = m_secretStore.loadSecret(QStringLiteral("google-oauth-tokens"), QStringLiteral("auth-tokens.json"));
    if (!raw.has_value()) {
        return std::nullopt;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(*raw);
    if (!doc.isObject()) {
        return std::nullopt;
    }
    return GoogleAuthTokens::fromJson(doc.object());
}

bool LibraryStorage::saveAuthTokens(const GoogleAuthTokens& tokens) const {
    if (!ensureDirectories()) {
        return false;
    }
    const QByteArray bytes = QJsonDocument(tokens.toJson()).toJson(QJsonDocument::Indented);
    return m_secretStore.saveSecret(QStringLiteral("google-oauth-tokens"), QStringLiteral("auth-tokens.json"), bytes);
}

void LibraryStorage::clearAuthTokens() const {
    m_secretStore.clearSecret(QStringLiteral("google-oauth-tokens"), QStringLiteral("auth-tokens.json"));
}

std::optional<PixivSession> LibraryStorage::loadPixivSession() const {
    const auto raw = m_secretStore.loadSecret(QStringLiteral("pixiv-session"), QStringLiteral("pixiv-session.json"));
    if (!raw.has_value()) {
        return std::nullopt;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(*raw);
    if (!doc.isObject()) {
        return std::nullopt;
    }
    return PixivSession::fromJson(doc.object());
}

bool LibraryStorage::savePixivSession(const PixivSession& session) const {
    if (!ensureDirectories()) {
        return false;
    }
    const QByteArray bytes = QJsonDocument(session.toJson()).toJson(QJsonDocument::Indented);
    return m_secretStore.saveSecret(QStringLiteral("pixiv-session"), QStringLiteral("pixiv-session.json"), bytes);
}

void LibraryStorage::clearPixivSession() const {
    m_secretStore.clearSecret(QStringLiteral("pixiv-session"), QStringLiteral("pixiv-session.json"));
}

GoogleSyncConfig LibraryStorage::bundledDefaultSyncConfig() {
    const QString envId = qEnvironmentVariable("FOLIO_GOOGLE_CLIENT_ID").trimmed();
    const QString envSecret = qEnvironmentVariable("FOLIO_GOOGLE_CLIENT_SECRET").trimmed();
    if (!envId.isEmpty()) {
        return GoogleSyncConfig{envId, envSecret, true};
    }

    QStringList candidatePaths;
    if (!QCoreApplication::applicationDirPath().isEmpty()) {
        candidatePaths.append(QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("oauth-defaults.json")));
    }
    const QStringList dataLocations = QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation);
    for (const QString& dir : dataLocations) {
        candidatePaths.append(QDir(dir).filePath(QStringLiteral("folio-linux/oauth-defaults.json")));
    }

    for (const QString& path : candidatePaths) {
        QFile f(path);
        if (f.exists() && f.open(QIODevice::ReadOnly)) {
            const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
            if (doc.isObject()) {
                const auto cfg = GoogleSyncConfig::fromJson(doc.object());
                if (cfg.isConfigured()) {
                    return cfg;
                }
            }
        }
    }

#ifdef FOLIO_BUNDLED_GOOGLE_CLIENT_ID
    const QString compiledId = QString::fromUtf8(FOLIO_BUNDLED_GOOGLE_CLIENT_ID).trimmed();
#ifdef FOLIO_BUNDLED_GOOGLE_CLIENT_SECRET
    const QString compiledSecret = QString::fromUtf8(FOLIO_BUNDLED_GOOGLE_CLIENT_SECRET).trimmed();
#else
    const QString compiledSecret;
#endif
    if (!compiledId.isEmpty()) {
        return GoogleSyncConfig{compiledId, compiledSecret, true};
    }
#endif

    return {};
}

GoogleSyncConfig LibraryStorage::loadSyncConfig() const {
    const GoogleSyncConfig defaults = bundledDefaultSyncConfig();
    QFile file(syncConfigPath());
    if (file.exists() && file.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        if (doc.isObject()) {
            GoogleSyncConfig decoded = GoogleSyncConfig::fromJson(doc.object());
            if (decoded.isConfigured()) {
                return decoded;
            }
            return GoogleSyncConfig{defaults.clientID, defaults.clientSecret, decoded.autoSyncEnabled};
        }
    }
    return defaults;
}

bool LibraryStorage::saveSyncConfig(const GoogleSyncConfig& config, QString* errorOut) const {
    if (!ensureDirectories(errorOut)) {
        return false;
    }
    const QByteArray bytes = QJsonDocument(config.toJson()).toJson(QJsonDocument::Indented);
    return writeAtomicJson(syncConfigPath(), bytes, true, errorOut);
}

QString LibraryStorage::writeSyncedPageData(
    const QByteArray& data,
    const QString& artworkId,
    const ArtworkPage& page,
    QString* errorOut) const {
    if (!ensureDirectories(errorOut)) {
        return {};
    }
    const QString normId = FolioUuid::normalize(artworkId);
    const QString artworkDir = QDir(artworksDirectoryPath()).filePath(normId);
    QDir().mkpath(artworkDir);

    QString normRel = page.relativePath;
    normRel.replace(QLatin1Char('\\'), QLatin1Char('/'));
    QString fileName = QFileInfo(normRel).fileName();
    if (fileName.isEmpty()) {
        const QString ext = QFileInfo(page.originalFileName).suffix().toLower();
        fileName = QStringLiteral("%1.%2").arg(page.id, ext.isEmpty() ? QStringLiteral("png") : ext);
    }

    const QString destPath = QDir(artworkDir).filePath(fileName);
    if (!writeAtomicJson(destPath, data, false, errorOut)) {
        return {};
    }
    return destPath;
}

QString LibraryStorage::filePathForPage(const ArtworkPage& page) const {
    QString rel = page.relativePath;
    rel.replace(QLatin1Char('\\'), QLatin1Char('/'));
    while (rel.startsWith(QLatin1Char('/'))) {
        rel.remove(0, 1);
    }
    return QDir(m_rootDir).filePath(rel);
}

std::optional<ArtworkPage> LibraryStorage::importImageFile(
    const QString& sourcePath,
    const QString& artworkId,
    QString* errorOut) const {
    if (!ensureDirectories(errorOut)) {
        return std::nullopt;
    }
    const QFileInfo srcInfo(sourcePath);
    if (!srcInfo.exists() || !srcInfo.isFile()) {
        if (errorOut) *errorOut = QStringLiteral("画像ファイルが見つかりません: %1").arg(sourcePath);
        return std::nullopt;
    }

    const QString normId = FolioUuid::normalize(artworkId);
    const QString artworkDir = QDir(artworksDirectoryPath()).filePath(normId);
    QDir().mkpath(artworkDir);

    const QString pageId = FolioUuid::create();
    const QString ext = srcInfo.suffix().isEmpty() ? QStringLiteral("png") : srcInfo.suffix().toLower();
    const QString fileName = QStringLiteral("%1.%2").arg(pageId, ext);
    const QString destPath = QDir(artworkDir).filePath(fileName);

    QFile::remove(destPath);
    if (!QFile::copy(sourcePath, destPath)) {
        if (errorOut) *errorOut = QStringLiteral("画像ファイルのコピーに失敗しました: %1").arg(sourcePath);
        return std::nullopt;
    }

    const QSize dims = ThumbnailCache::readPixelDimensions(destPath);
    const qint64 fileSize = QFileInfo(destPath).size();

    ArtworkPage page;
    page.id = pageId;
    page.relativePath = QStringLiteral("Artworks/%1/%2").arg(normId, fileName);
    page.originalFileName = srcInfo.fileName();
    page.pixelWidth = dims.width();
    page.pixelHeight = dims.height();
    page.fileSizeBytes = fileSize;
    return page;
}

void LibraryStorage::removePageFile(const ArtworkPage& page) const {
    const QString path = filePathForPage(page);
    ThumbnailCache::shared().invalidatePath(path);
    QFile::remove(path);
}

QString LibraryStorage::movePageFileToTrashStaging(const ArtworkPage& page) const {
    const QString srcPath = filePathForPage(page);
    ThumbnailCache::shared().invalidatePath(srcPath);
    if (!QFileInfo::exists(srcPath)) {
        return {};
    }
    const QString stagingDir = QDir(trashDirectoryPath()).filePath(QStringLiteral("_pages"));
    QDir().mkpath(stagingDir);
    const QString destPath = QDir(stagingDir).filePath(QStringLiteral("%1_%2").arg(FolioUuid::create(), QFileInfo(srcPath).fileName()));
    if (QFile::rename(srcPath, destPath)) {
        return destPath;
    }
    if (QFile::copy(srcPath, destPath)) {
        QFile::remove(srcPath);
        return destPath;
    }
    return {};
}

bool LibraryStorage::restorePageFileFromTrashStaging(const QString& stagedPath, const ArtworkPage& page) const {
    if (stagedPath.isEmpty() || !QFileInfo::exists(stagedPath)) {
        return false;
    }
    const QString destPath = filePathForPage(page);
    QDir().mkpath(QFileInfo(destPath).absolutePath());
    QFile::remove(destPath);
    if (QFile::rename(stagedPath, destPath)) {
        return true;
    }
    if (QFile::copy(stagedPath, destPath)) {
        QFile::remove(stagedPath);
        return true;
    }
    return false;
}

void LibraryStorage::removeArtworkDirectory(const QString& artworkId) const {
    const QString normId = FolioUuid::normalize(artworkId);
    if (normId.isEmpty()) return;
    const QString dirPath = QDir(artworksDirectoryPath()).filePath(normId);
    QDir(dirPath).removeRecursively();
}

bool LibraryStorage::moveArtworkToTrashDir(const QString& artworkId) const {
    const QString normId = FolioUuid::normalize(artworkId);
    if (normId.isEmpty()) return false;
    const QString srcDir = QDir(artworksDirectoryPath()).filePath(normId);
    if (!QDir(srcDir).exists()) return true;
    QDir().mkpath(trashDirectoryPath());
    const QString dstDir = QDir(trashDirectoryPath()).filePath(normId);
    QDir(dstDir).removeRecursively();
    return QDir().rename(srcDir, dstDir);
}

bool LibraryStorage::restoreArtworkFromTrashDir(const QString& artworkId) const {
    const QString normId = FolioUuid::normalize(artworkId);
    if (normId.isEmpty()) return false;
    const QString srcDir = QDir(trashDirectoryPath()).filePath(normId);
    if (!QDir(srcDir).exists()) return false;
    QDir().mkpath(artworksDirectoryPath());
    const QString dstDir = QDir(artworksDirectoryPath()).filePath(normId);
    QDir(dstDir).removeRecursively();
    return QDir().rename(srcDir, dstDir);
}

void LibraryStorage::removeTrashedArtworkDirectory(const QString& artworkId) const {
    const QString normId = FolioUuid::normalize(artworkId);
    if (normId.isEmpty()) return;
    const QString dirPath = QDir(trashDirectoryPath()).filePath(normId);
    QDir(dirPath).removeRecursively();
}

QStringList LibraryStorage::supportedImageExtensions() {
    return {
        QStringLiteral("png"),
        QStringLiteral("jpg"),
        QStringLiteral("jpeg"),
        QStringLiteral("webp"),
        QStringLiteral("gif"),
        QStringLiteral("heic"),
        QStringLiteral("heif"),
        QStringLiteral("avif"),
        QStringLiteral("tiff"),
        QStringLiteral("tif"),
        QStringLiteral("bmp")
    };
}

bool LibraryStorage::isSupportedImagePath(const QString& path) {
    const QFileInfo fi(path);
    if (fi.isDir()) {
        return false;
    }
    const QString ext = fi.suffix().toLower();
    return supportedImageExtensions().contains(ext);
}

QStringList LibraryStorage::expandImagePaths(const QList<QUrl>& urls) {
    QStringList localPaths;
    for (const QUrl& url : urls) {
        if (url.isLocalFile()) {
            localPaths.append(url.toLocalFile());
        } else if (QFileInfo::exists(url.toString())) {
            localPaths.append(url.toString());
        }
    }
    return expandImagePathsFromLocalPaths(localPaths);
}

QStringList LibraryStorage::expandImagePathsFromLocalPaths(const QStringList& localPaths) {
    QStringList result;
    for (const QString& path : localPaths) {
        const QFileInfo fi(path);
        if (!fi.exists()) {
            continue;
        }
        if (fi.isDir()) {
            QStringList folderFiles;
            QDirIterator it(path, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const QString filePath = it.next();
                if (isSupportedImagePath(filePath)) {
                    folderFiles.append(filePath);
                }
            }
            std::sort(folderFiles.begin(), folderFiles.end(), [](const QString& a, const QString& b) {
                return NaturalSort::lessThan(QFileInfo(a).fileName(), QFileInfo(b).fileName());
            });
            result.append(folderFiles);
        } else if (isSupportedImagePath(path)) {
            result.append(fi.absoluteFilePath());
        }
    }
    return result;
}

} // namespace folio
