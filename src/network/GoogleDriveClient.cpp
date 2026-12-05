#include "network/GoogleDriveClient.hpp"
#include "network/HttpClient.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QThread>
#include <QUrlQuery>

namespace folio {

DriveFile DriveFile::fromJson(const QJsonObject& obj) {
    DriveFile f;
    f.id = obj.value(QStringLiteral("id")).toString();
    f.name = obj.value(QStringLiteral("name")).toString();
    f.mimeType = obj.value(QStringLiteral("mimeType")).toString();
    for (const QJsonValue& p : obj.value(QStringLiteral("parents")).toArray()) {
        f.parents.append(p.toString());
    }
    if (obj.contains(QStringLiteral("modifiedTime"))) {
        f.modifiedTime = FolioDateCodec::fromIsoString(obj.value(QStringLiteral("modifiedTime")).toString());
    }
    if (obj.contains(QStringLiteral("size"))) {
        bool ok = false;
        const qint64 sz = obj.value(QStringLiteral("size")).toString().toLongLong(&ok);
        if (ok) f.sizeBytes = sz;
    }
    f.md5Checksum = obj.value(QStringLiteral("md5Checksum")).toString();
    const QJsonObject props = obj.value(QStringLiteral("appProperties")).toObject();
    for (auto it = props.constBegin(); it != props.constEnd(); ++it) {
        f.appProperties.insert(it.key(), it.value().toString());
    }
    f.trashed = obj.value(QStringLiteral("trashed")).toBool(false);
    return f;
}

static QJsonObject mapToJsonObject(const QMap<QString, QString>& map) {
    QJsonObject obj;
    for (auto it = map.constBegin(); it != map.constEnd(); ++it) {
        obj.insert(it.key(), it.value());
    }
    return obj;
}

GoogleDriveClient::GoogleDriveClient(TokenProvider tokenProvider)
    : m_tokenProvider(std::move(tokenProvider)) {}

std::optional<DriveRootStructure> GoogleDriveClient::ensureRootStructure(
    const QString& cachedRootId,
    const QString& cachedArtworksId,
    const QString& cachedTombstonesId,
    DriveCallResult* statusOut) {
    const auto filesOpt = listFolioFiles(statusOut);
    if (!filesOpt.has_value()) {
        return std::nullopt;
    }
    const QVector<DriveFile>& allFiles = *filesOpt;
    QMap<QString, DriveFile> byId;
    for (const DriveFile& f : allFiles) {
        byId.insert(f.id, f);
    }

    auto findFirst = [&](const std::function<bool(const DriveFile&)>& pred) -> std::optional<DriveFile> {
        for (const DriveFile& f : allFiles) {
            if (pred(f)) return f;
        }
        return std::nullopt;
    };

    std::optional<DriveFile> rootFolder;
    if (!cachedRootId.isEmpty() && byId.contains(cachedRootId)) {
        const DriveFile& cached = byId[cachedRootId];
        if (cached.isFolder() && !cached.trashed) {
            rootFolder = cached;
        }
    }
    if (!rootFolder.has_value()) {
        rootFolder = findFirst([](const DriveFile& f) {
            return f.isFolder() && f.appProperties.value(QStringLiteral("folioKind")) == QStringLiteral("root");
        });
    }
    if (!rootFolder.has_value()) {
        rootFolder = findFirst([](const DriveFile& f) {
            return f.isFolder() && f.name == QString::fromLatin1(RootFolderName);
        });
    }
    if (!rootFolder.has_value()) {
        rootFolder = createFolder(
            QString::fromLatin1(RootFolderName),
            QStringLiteral("root"),
            {
                {QStringLiteral("folioKind"), QStringLiteral("root")},
                {QStringLiteral("folioSchema"), QString::number(PortableArtwork::CurrentSchemaVersion)}
            },
            statusOut);
        if (!rootFolder.has_value()) return std::nullopt;
    }

    auto ensureChildFolder = [&](
        const QString& cachedId,
        const QString& kind,
        const QString& name) -> std::optional<DriveFile> {
        if (!cachedId.isEmpty() && byId.contains(cachedId)) {
            const DriveFile& c = byId[cachedId];
            if (c.isFolder() && c.parents.contains(rootFolder->id)) {
                return c;
            }
        }
        auto existing = findFirst([&](const DriveFile& f) {
            return f.isFolder()
                && f.parents.contains(rootFolder->id)
                && (f.appProperties.value(QStringLiteral("folioKind")) == kind || f.name == name);
        });
        if (existing.has_value()) return existing;
        return createFolder(
            name,
            rootFolder->id,
            {
                {QStringLiteral("folioKind"), kind},
                {QStringLiteral("folioSchema"), QString::number(PortableArtwork::CurrentSchemaVersion)}
            },
            statusOut);
    };

    auto artworksFolder = ensureChildFolder(cachedArtworksId, QStringLiteral("artworksRoot"), QString::fromLatin1(ArtworksFolderName));
    if (!artworksFolder.has_value()) return std::nullopt;

    auto tombstonesFolder = ensureChildFolder(cachedTombstonesId, QStringLiteral("tombstonesRoot"), QString::fromLatin1(TombstonesFolderName));
    if (!tombstonesFolder.has_value()) return std::nullopt;

    QString manifestId;
    if (auto existingManifest = findFirst([&](const DriveFile& f) {
        return !f.isFolder()
            && f.parents.contains(rootFolder->id)
            && (f.appProperties.value(QStringLiteral("folioKind")) == QStringLiteral("manifest")
                || f.name == QString::fromLatin1(ManifestFileName));
    })) {
        manifestId = existingManifest->id;
    } else {
        SyncManifest manifest;
        manifest.createdAt = QDateTime::currentDateTimeUtc();
        manifest.updatedAt = manifest.createdAt;
        manifest.lastDevicePlatform = QStringLiteral("linux");
        const QByteArray bytes = QJsonDocument(manifest.toJson()).toJson(QJsonDocument::Indented);
        auto created = uploadFile(
            QString::fromLatin1(ManifestFileName),
            QStringLiteral("application/json"),
            rootFolder->id,
            bytes,
            {
                {QStringLiteral("folioKind"), QStringLiteral("manifest")},
                {QStringLiteral("folioSchema"), QString::number(PortableArtwork::CurrentSchemaVersion)}
            },
            {},
            statusOut);
        if (!created.has_value()) return std::nullopt;
        manifestId = created->id;
    }

    DriveRootStructure structure;
    structure.rootFolderId = rootFolder->id;
    structure.artworksFolderId = artworksFolder->id;
    structure.tombstonesFolderId = tombstonesFolder->id;
    structure.manifestFileId = manifestId;
    return structure;
}

std::optional<QVector<DriveFile>> GoogleDriveClient::listFolioFiles(DriveCallResult* statusOut) {
    QVector<DriveFile> collected;
    QString pageToken;

    do {
        QUrl url(QStringLiteral("https://www.googleapis.com/drive/v3/files"));
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("q"), QStringLiteral("trashed = false"));
        q.addQueryItem(QStringLiteral("fields"), QStringLiteral("nextPageToken,files(id,name,mimeType,parents,modifiedTime,size,md5Checksum,appProperties,trashed)"));
        q.addQueryItem(QStringLiteral("pageSize"), QStringLiteral("1000"));
        q.addQueryItem(QStringLiteral("spaces"), QStringLiteral("drive"));
        if (!pageToken.isEmpty()) {
            q.addQueryItem(QStringLiteral("pageToken"), pageToken);
        }
        url.setQuery(q);

        const auto dataOpt = authorizedRequest(QStringLiteral("GET"), url, {}, {}, statusOut);
        if (!dataOpt.has_value()) {
            return std::nullopt;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(*dataOpt);
        if (!doc.isObject()) {
            if (statusOut) *statusOut = {false, false, 0, QStringLiteral("Google Drive からの応答を解析できませんでした。")};
            return std::nullopt;
        }
        const QJsonObject obj = doc.object();
        const QJsonArray filesArr = obj.value(QStringLiteral("files")).toArray();
        for (const QJsonValue& v : filesArr) {
            if (v.isObject()) {
                collected.append(DriveFile::fromJson(v.toObject()));
            }
        }
        pageToken = obj.value(QStringLiteral("nextPageToken")).toString();
    } while (!pageToken.isEmpty());

    return collected;
}

std::optional<DriveFile> GoogleDriveClient::createFolder(
    const QString& name,
    const QString& parentId,
    const QMap<QString, QString>& appProperties,
    DriveCallResult* statusOut) {
    QUrl url(QStringLiteral("https://www.googleapis.com/drive/v3/files"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("fields"), QStringLiteral("id,name,mimeType,parents,modifiedTime,size,md5Checksum,appProperties,trashed"));
    url.setQuery(q);

    QJsonObject payload;
    payload.insert(QStringLiteral("name"), name);
    payload.insert(QStringLiteral("mimeType"), QString::fromLatin1(FolderMimeType));
    payload.insert(QStringLiteral("parents"), QJsonArray{parentId});
    payload.insert(QStringLiteral("appProperties"), mapToJsonObject(appProperties));

    const auto dataOpt = authorizedRequest(
        QStringLiteral("POST"),
        url,
        "application/json; charset=utf-8",
        QJsonDocument(payload).toJson(QJsonDocument::Compact),
        statusOut);
    if (!dataOpt.has_value()) return std::nullopt;

    const QJsonDocument doc = QJsonDocument::fromJson(*dataOpt);
    if (!doc.isObject()) {
        if (statusOut) *statusOut = {false, false, 0, QStringLiteral("フォルダ作成応答を解析できませんでした。")};
        return std::nullopt;
    }
    return DriveFile::fromJson(doc.object());
}

std::optional<DriveFile> GoogleDriveClient::uploadFile(
    const QString& name,
    const QString& mimeType,
    const QString& parentId,
    const QByteArray& data,
    const QMap<QString, QString>& appProperties,
    const QString& existingFileId,
    DriveCallResult* statusOut) {
    const QString boundary = QStringLiteral("FolioDriveBoundary-%1").arg(FolioUuid::create());
    QJsonObject meta;
    meta.insert(QStringLiteral("name"), name);
    meta.insert(QStringLiteral("mimeType"), mimeType);
    meta.insert(QStringLiteral("appProperties"), mapToJsonObject(appProperties));

    QString urlStr;
    QString method;
    if (!existingFileId.isEmpty()) {
        urlStr = QStringLiteral("https://www.googleapis.com/upload/drive/v3/files/%1?uploadType=multipart&fields=id,name,mimeType,parents,modifiedTime,size,md5Checksum,appProperties,trashed")
            .arg(existingFileId);
        method = QStringLiteral("PATCH");
    } else {
        meta.insert(QStringLiteral("parents"), QJsonArray{parentId});
        urlStr = QStringLiteral("https://www.googleapis.com/upload/drive/v3/files?uploadType=multipart&fields=id,name,mimeType,parents,modifiedTime,size,md5Checksum,appProperties,trashed");
        method = QStringLiteral("POST");
    }

    const QByteArray metaBytes = QJsonDocument(meta).toJson(QJsonDocument::Compact);
    QByteArray body;
    body.append(QStringLiteral("--%1\r\n").arg(boundary).toUtf8());
    body.append("Content-Type: application/json; charset=UTF-8\r\n\r\n");
    body.append(metaBytes);
    body.append(QStringLiteral("\r\n--%1\r\n").arg(boundary).toUtf8());
    body.append(QStringLiteral("Content-Type: %1\r\n\r\n").arg(mimeType).toUtf8());
    body.append(data);
    body.append(QStringLiteral("\r\n--%1--\r\n").arg(boundary).toUtf8());

    const auto respOpt = authorizedRequest(
        method,
        QUrl(urlStr),
        QStringLiteral("multipart/related; boundary=%1").arg(boundary).toUtf8(),
        body,
        statusOut);
    if (!respOpt.has_value()) return std::nullopt;

    const QJsonDocument doc = QJsonDocument::fromJson(*respOpt);
    if (!doc.isObject()) {
        if (statusOut) *statusOut = {false, false, 0, QStringLiteral("アップロード応答を解析できませんでした。")};
        return std::nullopt;
    }
    return DriveFile::fromJson(doc.object());
}

std::optional<QByteArray> GoogleDriveClient::downloadData(const QString& fileId, DriveCallResult* statusOut) {
    const QUrl url(QStringLiteral("https://www.googleapis.com/drive/v3/files/%1?alt=media").arg(fileId));
    return authorizedRequest(QStringLiteral("GET"), url, {}, {}, statusOut);
}

bool GoogleDriveClient::trashFile(const QString& fileId, DriveCallResult* statusOut) {
    const QUrl url(QStringLiteral("https://www.googleapis.com/drive/v3/files/%1").arg(fileId));
    return authorizedRequest(
        QStringLiteral("PATCH"),
        url,
        "application/json; charset=utf-8",
        "{\"trashed\":true}",
        statusOut).has_value();
}

std::optional<QByteArray> GoogleDriveClient::authorizedRequest(
    const QString& method,
    const QUrl& url,
    const QByteArray& contentType,
    const QByteArray& body,
    DriveCallResult* statusOut) {
    QString tokenErr;
    const auto tokenOpt = m_tokenProvider ? m_tokenProvider(&tokenErr) : std::nullopt;
    if (!tokenOpt.has_value() || tokenOpt->isEmpty()) {
        if (statusOut) {
            *statusOut = {false, true, 401,
                tokenErr.isEmpty() ? QStringLiteral("Google アカウントの認証が必要です。") : tokenErr};
        }
        return std::nullopt;
    }

    constexpr int MaxAttempts = 3;
    QString lastErr;
    int lastCode = 0;

    for (int attempt = 1; attempt <= MaxAttempts; ++attempt) {
        QVector<QPair<QByteArray, QByteArray>> headers = {
            {"Authorization", QByteArray("Bearer ") + tokenOpt->toUtf8()}
        };
        if (!contentType.isEmpty()) {
            headers.append({"Content-Type", contentType});
        }

        const HttpResponse resp = HttpClient::request(method, url, headers, body, 120000);
        lastCode = resp.statusCode;

        if (resp.statusCode == 401) {
            if (statusOut) {
                *statusOut = {false, true, 401, QStringLiteral("Google Drive の認証が期限切れか無効です。再サインインしてください。")};
            }
            return std::nullopt;
        }

        if ((resp.statusCode == 429 || (resp.statusCode >= 500 && resp.statusCode <= 504)) && attempt < MaxAttempts) {
            QThread::msleep(static_cast<unsigned long>(attempt * 500));
            continue;
        }

        if (resp.networkError) {
            lastErr = resp.errorString;
            if (resp.transientNetworkError && attempt < MaxAttempts) {
                QThread::msleep(static_cast<unsigned long>(attempt * 400));
                continue;
            }
            if (statusOut) *statusOut = {false, false, 0, lastErr};
            return std::nullopt;
        }

        if (resp.statusCode >= 200 && resp.statusCode < 300) {
            if (statusOut) *statusOut = {true, false, resp.statusCode, {}};
            return resp.body;
        }

        QString detail;
        const QJsonDocument errDoc = QJsonDocument::fromJson(resp.body);
        if (errDoc.isObject()) {
            detail = errDoc.object().value(QStringLiteral("error")).toObject().value(QStringLiteral("message")).toString();
        }
        if (detail.isEmpty()) {
            detail = QString::fromUtf8(resp.body);
        }
        if (detail.isEmpty()) {
            detail = QStringLiteral("Unknown error");
        }
        if (statusOut) *statusOut = {false, false, resp.statusCode, detail};
        return std::nullopt;
    }

    if (statusOut) *statusOut = {false, false, lastCode, lastErr};
    return std::nullopt;
}

} // namespace folio
