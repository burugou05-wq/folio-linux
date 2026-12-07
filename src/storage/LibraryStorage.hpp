#pragma once

#include "core/ArtworkModels.hpp"
#include "storage/SecretStore.hpp"
#include "storage/SqliteCacheStore.hpp"

#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>

#include <optional>

namespace folio {

class LibraryStorage {
public:
    explicit LibraryStorage(QString rootDir = {});

    QString rootDir() const { return m_rootDir; }
    QString metadataPath() const;
    QString visionCachePath() const;
    QString visionDatabasePath() const;
    QString syncStatePath() const;
    QString syncConfigPath() const;
    QString artworksDirectoryPath() const;
    QString trashDirectoryPath() const;
    QString trashMetadataPath() const;

    bool ensureDirectories(QString* errorOut = nullptr) const;

    QVector<Artwork> loadArtworks(QString* errorOut = nullptr) const;
    bool saveArtworks(const QVector<Artwork>& artworks, QString* errorOut = nullptr) const;
    QVector<TrashedArtwork> loadTrashedArtworks(QString* errorOut = nullptr) const;
    bool saveTrashedArtworks(const QVector<TrashedArtwork>& items, QString* errorOut = nullptr) const;
    bool saveVisualAnalysis(const VisualAnalysis& analysis, const QString& artworkId, QString* errorOut = nullptr) const;
    void removeVisualAnalysis(const QString& artworkId) const;

    SyncState loadSyncState() const;
    bool saveSyncState(const SyncState& state, QString* errorOut = nullptr) const;

    std::optional<GoogleAuthTokens> loadAuthTokens() const;
    bool saveAuthTokens(const GoogleAuthTokens& tokens) const;
    void clearAuthTokens() const;

    std::optional<PixivSession> loadPixivSession() const;
    bool savePixivSession(const PixivSession& session) const;
    void clearPixivSession() const;

    static GoogleSyncConfig bundledDefaultSyncConfig();
    GoogleSyncConfig loadSyncConfig() const;
    bool saveSyncConfig(const GoogleSyncConfig& config, QString* errorOut = nullptr) const;

    QString writeSyncedPageData(const QByteArray& data, const QString& artworkId, const ArtworkPage& page, QString* errorOut = nullptr) const;
    QString filePathForPage(const ArtworkPage& page) const;
    std::optional<ArtworkPage> importImageFile(const QString& sourcePath, const QString& artworkId, QString* errorOut = nullptr) const;
    void removePageFile(const ArtworkPage& page) const;
    QString movePageFileToTrashStaging(const ArtworkPage& page) const;
    bool restorePageFileFromTrashStaging(const QString& stagedPath, const ArtworkPage& page) const;
    void removeArtworkDirectory(const QString& artworkId) const;
    bool moveArtworkToTrashDir(const QString& artworkId) const;
    bool restoreArtworkFromTrashDir(const QString& artworkId) const;
    void removeTrashedArtworkDirectory(const QString& artworkId) const;

    static bool isSupportedImagePath(const QString& path);
    static QStringList supportedImageExtensions();
    static QStringList expandImagePaths(const QList<QUrl>& urls);
    static QStringList expandImagePathsFromLocalPaths(const QStringList& localPaths);

private:
    QString m_rootDir;
    mutable SqliteCacheStore m_cacheStore;
    mutable SecretStore m_secretStore;

    bool saveMetadataOnly(const QVector<Artwork>& artworks, QString* errorOut) const;
    static bool writeAtomicJson(const QString& filePath, const QByteArray& bytes, bool restrictPerms, QString* errorOut);
};

} // namespace folio
