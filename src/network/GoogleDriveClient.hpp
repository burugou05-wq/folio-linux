#pragma once

#include "core/ArtworkModels.hpp"

#include <QByteArray>
#include <QDateTime>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>
#include <optional>

namespace folio {

struct DriveFile {
    QString id;
    QString name;
    QString mimeType;
    QStringList parents;
    QDateTime modifiedTime;
    qint64 sizeBytes = -1;
    QString md5Checksum;
    QMap<QString, QString> appProperties;
    bool trashed = false;

    bool isFolder() const { return mimeType == QStringLiteral("application/vnd.google-apps.folder"); }
    static DriveFile fromJson(const QJsonObject& obj);
};

struct DriveRootStructure {
    QString rootFolderId;
    QString artworksFolderId;
    QString tombstonesFolderId;
    QString manifestFileId;
};

struct DriveCallResult {
    bool ok = false;
    bool unauthorized = false;
    int statusCode = 0;
    QString errorMessage;
};

class IGoogleDriveTransport {
public:
    virtual ~IGoogleDriveTransport() = default;

    virtual std::optional<DriveRootStructure> ensureRootStructure(
        const QString& cachedRootId,
        const QString& cachedArtworksId,
        const QString& cachedTombstonesId,
        DriveCallResult* statusOut) = 0;

    virtual std::optional<QVector<DriveFile>> listFolioFiles(DriveCallResult* statusOut) = 0;

    virtual std::optional<DriveFile> createFolder(
        const QString& name,
        const QString& parentId,
        const QMap<QString, QString>& appProperties,
        DriveCallResult* statusOut) = 0;

    virtual std::optional<DriveFile> uploadFile(
        const QString& name,
        const QString& mimeType,
        const QString& parentId,
        const QByteArray& data,
        const QMap<QString, QString>& appProperties,
        const QString& existingFileId,
        DriveCallResult* statusOut) = 0;

    virtual std::optional<QByteArray> downloadData(const QString& fileId, DriveCallResult* statusOut) = 0;
    virtual bool trashFile(const QString& fileId, DriveCallResult* statusOut) = 0;
};

class GoogleDriveClient : public IGoogleDriveTransport {
public:
    static constexpr const char* FolderMimeType = "application/vnd.google-apps.folder";
    static constexpr const char* RootFolderName = "Folio";
    static constexpr const char* ArtworksFolderName = "Artworks";
    static constexpr const char* TombstonesFolderName = "Tombstones";
    static constexpr const char* ManifestFileName = "sync-manifest.json";

    using TokenProvider = std::function<std::optional<QString>(QString* errorOut)>;

    explicit GoogleDriveClient(TokenProvider tokenProvider);

    std::optional<DriveRootStructure> ensureRootStructure(
        const QString& cachedRootId,
        const QString& cachedArtworksId,
        const QString& cachedTombstonesId,
        DriveCallResult* statusOut) override;

    std::optional<QVector<DriveFile>> listFolioFiles(DriveCallResult* statusOut) override;

    std::optional<DriveFile> createFolder(
        const QString& name,
        const QString& parentId,
        const QMap<QString, QString>& appProperties,
        DriveCallResult* statusOut) override;

    std::optional<DriveFile> uploadFile(
        const QString& name,
        const QString& mimeType,
        const QString& parentId,
        const QByteArray& data,
        const QMap<QString, QString>& appProperties,
        const QString& existingFileId,
        DriveCallResult* statusOut) override;

    std::optional<QByteArray> downloadData(const QString& fileId, DriveCallResult* statusOut) override;
    bool trashFile(const QString& fileId, DriveCallResult* statusOut) override;

private:
    TokenProvider m_tokenProvider;

    std::optional<QByteArray> authorizedRequest(
        const QString& method,
        const QUrl& url,
        const QByteArray& contentType,
        const QByteArray& body,
        DriveCallResult* statusOut);
};

} // namespace folio
