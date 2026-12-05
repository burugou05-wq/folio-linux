#include "sync/LibrarySyncEngine.hpp"
#include "storage/ThumbnailCache.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSet>

#include <algorithm>

namespace folio {

namespace {

struct RemoteIndex {
    QMap<QString, DriveFile> artworkFolders;
    QMap<QString, DriveFile> tombstones;
    QMap<QString, QVector<DriveFile>> childrenByParent;
};

RemoteIndex buildRemoteIndex(const QVector<DriveFile>& files, const DriveRootStructure& root) {
    RemoteIndex index;
    for (const DriveFile& file : files) {
        if (file.trashed) continue;
        for (const QString& parentId : file.parents) {
            index.childrenByParent[parentId].append(file);
        }

        if (file.isFolder() && file.parents.contains(root.artworksFolderId)) {
            const QString rawId = file.appProperties.value(QStringLiteral("artworkId"), file.name);
            const QString norm = FolioUuid::normalize(rawId);
            if (!norm.isEmpty()) {
                index.artworkFolders.insert(norm, file);
            }
        } else if (!file.isFolder() && file.parents.contains(root.tombstonesFolderId)) {
            QString base = file.name;
            if (base.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive)) {
                base.chop(5);
            }
            const QString rawId = file.appProperties.value(QStringLiteral("artworkId"), base);
            const QString norm = FolioUuid::normalize(rawId);
            if (!norm.isEmpty()) {
                index.tombstones.insert(norm, file);
            }
        }
    }
    return index;
}

const DriveFile* findMetaFile(const QVector<DriveFile>& children) {
    for (const DriveFile& child : children) {
        if (!child.isFolder()
            && (child.appProperties.value(QStringLiteral("folioKind")) == QStringLiteral("artworkMeta")
                || child.name == QStringLiteral("artwork.json"))) {
            return &child;
        }
    }
    return nullptr;
}

} // namespace

LibrarySyncEngine::LibrarySyncEngine(IGoogleDriveTransport& transport)
    : m_transport(transport) {}

bool LibrarySyncEngine::isNewer(const QDateTime& lhs, const QDateTime& rhs) {
    if (!lhs.isValid()) return false;
    if (!rhs.isValid()) return true;
    return rhs.msecsTo(lhs) > DateEqualityToleranceMs;
}

QString LibrarySyncEngine::remoteFileName(const ArtworkPage& page) {
    QString norm = page.relativePath;
    norm.replace(QLatin1Char('\\'), QLatin1Char('/'));
    const QString last = QFileInfo(norm).fileName();
    if (!last.isEmpty()) {
        return last;
    }
    const QString ext = QFileInfo(page.originalFileName).suffix().toLower();
    return QStringLiteral("%1.%2").arg(page.id, ext.isEmpty() ? QStringLiteral("png") : ext);
}

QString LibrarySyncEngine::mimeTypeForFileName(const QString& fileName) {
    const QString ext = QFileInfo(fileName).suffix().toLower();
    if (ext == QStringLiteral("png")) return QStringLiteral("image/png");
    if (ext == QStringLiteral("jpg") || ext == QStringLiteral("jpeg")) return QStringLiteral("image/jpeg");
    if (ext == QStringLiteral("webp")) return QStringLiteral("image/webp");
    if (ext == QStringLiteral("gif")) return QStringLiteral("image/gif");
    if (ext == QStringLiteral("heic")) return QStringLiteral("image/heic");
    if (ext == QStringLiteral("heif")) return QStringLiteral("image/heif");
    if (ext == QStringLiteral("avif")) return QStringLiteral("image/avif");
    if (ext == QStringLiteral("tiff") || ext == QStringLiteral("tif")) return QStringLiteral("image/tiff");
    if (ext == QStringLiteral("bmp")) return QStringLiteral("image/bmp");
    return QStringLiteral("application/octet-stream");
}

SyncExecutionResult LibrarySyncEngine::sync(
    const QVector<Artwork>& localArtworks,
    const SyncState& initialState,
    const LibraryStorage& storage,
    const std::function<void(const QString&)>& onProgress) const {
    auto report = [&](const QString& msg) {
        if (onProgress) onProgress(msg);
    };

    SyncState state = initialState;
    if (state.deviceId.isEmpty()) {
        state.deviceId = FolioUuid::create();
    }
    SyncSummary summary;
    QStringList needsVisualIndex;
    DriveCallResult callStatus;

    report(QStringLiteral("Google Drive の Folio フォルダを確認しています..."));
    const auto rootOpt = m_transport.ensureRootStructure(
        state.rootFolderId,
        state.artworksFolderId,
        state.tombstonesFolderId,
        &callStatus);
    if (!rootOpt.has_value()) {
        return {false, callStatus.unauthorized, callStatus.statusCode, callStatus.errorMessage, {}, state, summary, {}};
    }
    const DriveRootStructure root = *rootOpt;
    state.rootFolderId = root.rootFolderId;
    state.artworksFolderId = root.artworksFolderId;
    state.tombstonesFolderId = root.tombstonesFolderId;

    report(QStringLiteral("リモートライブラリの一覧を取得しています..."));
    const auto filesOpt = m_transport.listFolioFiles(&callStatus);
    if (!filesOpt.has_value()) {
        return {false, callStatus.unauthorized, callStatus.statusCode, callStatus.errorMessage, {}, state, summary, {}};
    }
    const RemoteIndex remoteIndex = buildRemoteIndex(*filesOpt, root);

    QMap<QString, Artwork> workingById;
    QStringList localOrder;
    for (const Artwork& art : localArtworks) {
        const QString id = FolioUuid::normalize(art.id);
        if (id.isEmpty()) continue;
        workingById.insert(id, art);
        localOrder.append(id);
    }

    QSet<QString> allKnownIds;
    for (auto it = workingById.constBegin(); it != workingById.constEnd(); ++it) allKnownIds.insert(it.key());
    for (auto it = remoteIndex.artworkFolders.constBegin(); it != remoteIndex.artworkFolders.constEnd(); ++it) allKnownIds.insert(it.key());
    for (auto it = remoteIndex.tombstones.constBegin(); it != remoteIndex.tombstones.constEnd(); ++it) allKnownIds.insert(it.key());
    for (auto it = state.pendingDeletions.constBegin(); it != state.pendingDeletions.constEnd(); ++it) {
        const QString norm = FolioUuid::normalize(it.key());
        if (!norm.isEmpty()) allKnownIds.insert(norm);
    }

    QStringList sortedIds = allKnownIds.values();
    std::sort(sortedIds.begin(), sortedIds.end());

    const int total = qMax(static_cast<int>(sortedIds.size()), 1);
    QStringList newlyAddedIds;

    for (int offset = 0; offset < sortedIds.size(); ++offset) {
        const QString& artworkId = sortedIds.at(offset);
        const bool hasLocal = workingById.contains(artworkId);
        const Artwork* local = hasLocal ? &workingById[artworkId] : nullptr;

        const auto folderIt = remoteIndex.artworkFolders.constFind(artworkId);
        const DriveFile* remoteFolder = (folderIt != remoteIndex.artworkFolders.constEnd()) ? &folderIt.value() : nullptr;
        const QVector<DriveFile> remoteChildren = remoteFolder
            ? remoteIndex.childrenByParent.value(remoteFolder->id)
            : QVector<DriveFile>{};
        const DriveFile* remoteMetaFile = findMetaFile(remoteChildren);

        const auto tombIt = remoteIndex.tombstones.constFind(artworkId);
        const DriveFile* remoteTombstoneFile = (tombIt != remoteIndex.tombstones.constEnd()) ? &tombIt.value() : nullptr;
        const std::optional<QDateTime> localDeletedAt = state.pendingDeletionDate(artworkId);

        QDateTime remoteUpdatedAt;
        if (remoteMetaFile) {
            const QString prop = remoteMetaFile->appProperties.value(QStringLiteral("updatedAt"));
            remoteUpdatedAt = FolioDateCodec::fromIsoString(prop);
            if (!remoteUpdatedAt.isValid()) {
                remoteUpdatedAt = remoteMetaFile->modifiedTime;
            }
        }

        std::optional<QDateTime> remoteDeletedAt;
        if (remoteTombstoneFile) {
            const QString prop = remoteTombstoneFile->appProperties.value(QStringLiteral("deletedAt"));
            QDateTime parsed = FolioDateCodec::fromIsoString(prop);
            if (!parsed.isValid()) {
                DriveCallResult tombRes;
                if (const auto data = m_transport.downloadData(remoteTombstoneFile->id, &tombRes)) {
                    const QJsonDocument doc = QJsonDocument::fromJson(*data);
                    if (doc.isObject()) {
                        if (auto t = ArtworkTombstone::fromJson(doc.object())) {
                            parsed = t->deletedAt;
                        }
                    }
                }
            }
            if (!parsed.isValid()) {
                parsed = remoteTombstoneFile->modifiedTime.isValid()
                    ? remoteTombstoneFile->modifiedTime
                    : QDateTime::fromMSecsSinceEpoch(0, QTimeZone::utc());
            }
            remoteDeletedAt = parsed;
        }

        const auto previousRecord = state.recordFor(artworkId);

        // 1. Evaluate deletions / tombstones first
        std::optional<QDateTime> effectiveDeletedAt;
        if (localDeletedAt && remoteDeletedAt) {
            effectiveDeletedAt = (*localDeletedAt >= *remoteDeletedAt) ? localDeletedAt : remoteDeletedAt;
        } else if (localDeletedAt) {
            effectiveDeletedAt = localDeletedAt;
        } else if (remoteDeletedAt) {
            effectiveDeletedAt = remoteDeletedAt;
        }

        if (effectiveDeletedAt.has_value()) {
            const bool localEditedAfterDelete = local && isNewer(local->updatedAt, *effectiveDeletedAt);
            const bool remoteChangedSinceSync = previousRecord.has_value()
                ? (remoteUpdatedAt.isValid() && isNewer(remoteUpdatedAt, previousRecord->lastSyncedUpdatedAt))
                : remoteUpdatedAt.isValid();
            const bool remoteEditedAfterDelete = remoteChangedSinceSync
                && remoteUpdatedAt.isValid()
                && isNewer(remoteUpdatedAt, *effectiveDeletedAt);

            if (!localEditedAfterDelete && !remoteEditedAfterDelete) {
                if (localDeletedAt.has_value()) {
                    report(QStringLiteral("削除を Drive に反映しています (%1/%2)...").arg(offset + 1).arg(total));
                    if (remoteFolder) {
                        if (!m_transport.trashFile(remoteFolder->id, &callStatus)) {
                            return {false, callStatus.unauthorized, callStatus.statusCode, callStatus.errorMessage, {}, state, summary, {}};
                        }
                    }
                    if (!remoteTombstoneFile) {
                        ArtworkTombstone tombstone;
                        tombstone.artworkId = artworkId;
                        tombstone.deletedAt = *localDeletedAt;
                        tombstone.deletedByDeviceId = state.deviceId;
                        const QByteArray bytes = QJsonDocument(tombstone.toJson()).toJson(QJsonDocument::Indented);
                        if (!m_transport.uploadFile(
                                QStringLiteral("%1.json").arg(artworkId),
                                QStringLiteral("application/json"),
                                root.tombstonesFolderId,
                                bytes,
                                {
                                    {QStringLiteral("folioKind"), QStringLiteral("tombstone")},
                                    {QStringLiteral("artworkId"), artworkId},
                                    {QStringLiteral("deletedAt"), FolioDateCodec::toIsoString(*localDeletedAt)},
                                    {QStringLiteral("folioSchema"), QString::number(PortableArtwork::CurrentSchemaVersion)}
                                },
                                {},
                                &callStatus)) {
                            return {false, callStatus.unauthorized, callStatus.statusCode, callStatus.errorMessage, {}, state, summary, {}};
                        }
                    }
                    state.clearPendingDeletion(artworkId);
                    state.removeRecord(artworkId);
                    summary.deletedRemotelyCount += 1;
                } else if (local != nullptr) {
                    report(QStringLiteral("リモート削除をローカルに反映しています (%1/%2)...").arg(offset + 1).arg(total));
                    workingById.remove(artworkId);
                    storage.removeArtworkDirectory(artworkId);
                    storage.removeVisualAnalysis(artworkId);
                    state.removeRecord(artworkId);
                    summary.deletedLocallyCount += 1;
                } else {
                    state.removeRecord(artworkId);
                    summary.skippedCount += 1;
                }
                continue;
            } else {
                state.clearPendingDeletion(artworkId);
            }
        }

        // 2. Compare local vs remote
        if (local && remoteFolder && remoteMetaFile) {
            QDateTime resolvedRemoteUpdatedAt = remoteUpdatedAt;
            std::optional<PortableArtwork> prefetchedPortable;
            if (!resolvedRemoteUpdatedAt.isValid()) {
                const auto metaData = m_transport.downloadData(remoteMetaFile->id, &callStatus);
                if (!metaData.has_value()) {
                    return {false, callStatus.unauthorized, callStatus.statusCode, callStatus.errorMessage, {}, state, summary, {}};
                }
                const QJsonDocument doc = QJsonDocument::fromJson(*metaData);
                if (!doc.isObject()) {
                    return {false, false, 0, QStringLiteral("artwork.json の解析に失敗しました。"), {}, state, summary, {}};
                }
                prefetchedPortable = PortableArtwork::fromJson(doc.object());
                if (!prefetchedPortable.has_value()) {
                    return {false, false, 0, QStringLiteral("artwork.json の必須項目が不足しています。"), {}, state, summary, {}};
                }
                resolvedRemoteUpdatedAt = prefetchedPortable->updatedAt;
            }

            bool localChanged = true;
            bool remoteChanged = true;
            if (previousRecord.has_value()) {
                localChanged = isNewer(local->updatedAt, previousRecord->lastSyncedUpdatedAt);
                remoteChanged = isNewer(resolvedRemoteUpdatedAt, previousRecord->lastSyncedUpdatedAt);
            }

            if (!localChanged && !remoteChanged) {
                summary.skippedCount += 1;
            } else if (localChanged && !remoteChanged) {
                report(QStringLiteral("「%1」をアップロードしています...").arg(local->displayTitle()));
                const auto rec = uploadArtwork(*local, remoteFolder, remoteChildren, root.artworksFolderId, storage, &callStatus);
                if (!rec.has_value()) {
                    return {false, callStatus.unauthorized, callStatus.statusCode, callStatus.errorMessage, {}, state, summary, {}};
                }
                state.setRecord(*rec);
                summary.uploadedCount += 1;
            } else if (!localChanged && remoteChanged) {
                report(QStringLiteral("「%1」の更新をダウンロードしています...").arg(local->displayTitle()));
                const auto dl = downloadArtwork(artworkId, *remoteFolder, *remoteMetaFile, prefetchedPortable, remoteChildren, local, storage, &callStatus);
                if (!dl.has_value()) {
                    return {false, callStatus.unauthorized, callStatus.statusCode, callStatus.errorMessage, {}, state, summary, {}};
                }
                workingById.insert(artworkId, dl->first);
                if (dl->second) needsVisualIndex.append(artworkId);
                state.setRecord(SyncedArtworkRecord{
                    artworkId,
                    dl->first.updatedAt,
                    remoteFolder->id,
                    remoteMetaFile->id,
                    dl->first.coverPage() ? dl->first.coverPage()->id : QString()
                });
                summary.downloadedCount += 1;
            } else {
                // Both changed: Last-Write-Wins (remote wins on equal timestamp)
                if (isNewer(local->updatedAt, resolvedRemoteUpdatedAt)) {
                    report(QStringLiteral("「%1」をアップロードしています...").arg(local->displayTitle()));
                    const auto rec = uploadArtwork(*local, remoteFolder, remoteChildren, root.artworksFolderId, storage, &callStatus);
                    if (!rec.has_value()) {
                        return {false, callStatus.unauthorized, callStatus.statusCode, callStatus.errorMessage, {}, state, summary, {}};
                    }
                    state.setRecord(*rec);
                    summary.uploadedCount += 1;
                } else if (isNewer(resolvedRemoteUpdatedAt, local->updatedAt)) {
                    report(QStringLiteral("「%1」の更新をダウンロードしています...").arg(local->displayTitle()));
                    const auto dl = downloadArtwork(artworkId, *remoteFolder, *remoteMetaFile, prefetchedPortable, remoteChildren, local, storage, &callStatus);
                    if (!dl.has_value()) {
                        return {false, callStatus.unauthorized, callStatus.statusCode, callStatus.errorMessage, {}, state, summary, {}};
                    }
                    workingById.insert(artworkId, dl->first);
                    if (dl->second) needsVisualIndex.append(artworkId);
                    state.setRecord(SyncedArtworkRecord{
                        artworkId,
                        dl->first.updatedAt,
                        remoteFolder->id,
                        remoteMetaFile->id,
                        dl->first.coverPage() ? dl->first.coverPage()->id : QString()
                    });
                    summary.downloadedCount += 1;
                } else {
                    state.setRecord(SyncedArtworkRecord{
                        artworkId,
                        local->updatedAt,
                        remoteFolder->id,
                        remoteMetaFile->id,
                        local->coverPage() ? local->coverPage()->id : QString()
                    });
                    summary.skippedCount += 1;
                }
            }
        } else if (local && !remoteMetaFile) {
            if (previousRecord.has_value() && !remoteFolder && !isNewer(local->updatedAt, previousRecord->lastSyncedUpdatedAt)) {
                report(QStringLiteral("Drive から削除された作品を整理しています..."));
                workingById.remove(artworkId);
                storage.removeArtworkDirectory(artworkId);
                storage.removeVisualAnalysis(artworkId);
                state.removeRecord(artworkId);
                summary.deletedLocallyCount += 1;
            } else {
                report(QStringLiteral("「%1」をアップロードしています...").arg(local->displayTitle()));
                const auto rec = uploadArtwork(*local, remoteFolder, remoteChildren, root.artworksFolderId, storage, &callStatus);
                if (!rec.has_value()) {
                    return {false, callStatus.unauthorized, callStatus.statusCode, callStatus.errorMessage, {}, state, summary, {}};
                }
                state.setRecord(*rec);
                summary.uploadedCount += 1;
            }
        } else if (!local && remoteFolder && remoteMetaFile) {
            report(QStringLiteral("新しい作品をダウンロードしています (%1/%2)...").arg(offset + 1).arg(total));
            const auto dl = downloadArtwork(artworkId, *remoteFolder, *remoteMetaFile, std::nullopt, remoteChildren, nullptr, storage, &callStatus);
            if (!dl.has_value()) {
                return {false, callStatus.unauthorized, callStatus.statusCode, callStatus.errorMessage, {}, state, summary, {}};
            }
            workingById.insert(artworkId, dl->first);
            newlyAddedIds.append(artworkId);
            if (dl->second) needsVisualIndex.append(artworkId);
            state.setRecord(SyncedArtworkRecord{
                artworkId,
                dl->first.updatedAt,
                remoteFolder->id,
                remoteMetaFile->id,
                dl->first.coverPage() ? dl->first.coverPage()->id : QString()
            });
            summary.downloadedCount += 1;
        } else {
            summary.skippedCount += 1;
        }
    }

    QVector<Artwork> newArtworks;
    QSet<QString> newSet;
    for (const QString& id : newlyAddedIds) {
        newSet.insert(id);
        if (workingById.contains(id)) {
            newArtworks.append(workingById[id]);
        }
    }
    std::sort(newArtworks.begin(), newArtworks.end(), [](const Artwork& a, const Artwork& b) {
        return a.createdAt > b.createdAt;
    });

    QVector<Artwork> mergedArtworks = newArtworks;
    for (const QString& id : localOrder) {
        if (!newSet.contains(id) && workingById.contains(id)) {
            mergedArtworks.append(workingById[id]);
        }
    }

    const QDateTime now = QDateTime::currentDateTimeUtc();
    state.lastSyncedAt = now;
    summary.completedAt = now;

    return {true, false, 200, {}, mergedArtworks, state, summary, needsVisualIndex};
}

std::optional<SyncedArtworkRecord> LibrarySyncEngine::uploadArtwork(
    const Artwork& artwork,
    const DriveFile* existingFolder,
    const QVector<DriveFile>& existingChildren,
    const QString& artworksFolderId,
    const LibraryStorage& storage,
    DriveCallResult* statusOut) const {
    DriveFile folder;
    if (existingFolder) {
        folder = *existingFolder;
    } else {
        auto created = m_transport.createFolder(
            artwork.id,
            artworksFolderId,
            {
                {QStringLiteral("folioKind"), QStringLiteral("artworkFolder")},
                {QStringLiteral("artworkId"), artwork.id},
                {QStringLiteral("folioSchema"), QString::number(PortableArtwork::CurrentSchemaVersion)}
            },
            statusOut);
        if (!created.has_value()) return std::nullopt;
        folder = *created;
    }

    const DriveFile* existingMeta = findMetaFile(existingChildren);
    QVector<DriveFile> existingPageFiles;
    for (const DriveFile& c : existingChildren) {
        if (!c.isFolder() && (!existingMeta || c.id != existingMeta->id)) {
            existingPageFiles.append(c);
        }
    }

    QMap<QString, DriveFile> existingByPageId;
    QMap<QString, DriveFile> existingByName;
    for (const DriveFile& f : existingPageFiles) {
        const QString pageId = FolioUuid::normalize(f.appProperties.value(QStringLiteral("pageId")));
        if (!pageId.isEmpty()) existingByPageId.insert(pageId, f);
        existingByName.insert(f.name, f);
    }

    QSet<QString> keptRemoteFileIds;
    for (const ArtworkPage& page : artwork.pages) {
        const QString localPath = storage.filePathForPage(page);
        QFile f(localPath);
        if (!f.exists() || !f.open(QIODevice::ReadOnly)) continue;
        const QByteArray pageData = f.readAll();

        const QString fileName = remoteFileName(page);
        const QString normPageId = FolioUuid::normalize(page.id);
        const DriveFile* existingRemote = nullptr;
        if (existingByPageId.contains(normPageId)) {
            existingRemote = &existingByPageId[normPageId];
        } else if (existingByName.contains(fileName)) {
            existingRemote = &existingByName[fileName];
        }

        if (existingRemote && existingRemote->sizeBytes >= 0 && existingRemote->sizeBytes == pageData.size()) {
            keptRemoteFileIds.insert(existingRemote->id);
            continue;
        }

        auto uploaded = m_transport.uploadFile(
            fileName,
            mimeTypeForFileName(fileName),
            folder.id,
            pageData,
            {
                {QStringLiteral("folioKind"), QStringLiteral("artworkPage")},
                {QStringLiteral("artworkId"), artwork.id},
                {QStringLiteral("pageId"), page.id}
            },
            existingRemote ? existingRemote->id : QString(),
            statusOut);
        if (!uploaded.has_value()) return std::nullopt;
        keptRemoteFileIds.insert(uploaded->id);
    }

    for (const DriveFile& remoteFile : existingPageFiles) {
        if (!keptRemoteFileIds.contains(remoteFile.id)) {
            if (!m_transport.trashFile(remoteFile.id, statusOut)) return std::nullopt;
        }
    }

    const PortableArtwork portable = PortableArtwork::fromArtwork(artwork);
    const QByteArray metaBytes = QJsonDocument(portable.toJson()).toJson(QJsonDocument::Indented);
    auto uploadedMeta = m_transport.uploadFile(
        QStringLiteral("artwork.json"),
        QStringLiteral("application/json"),
        folder.id,
        metaBytes,
        {
            {QStringLiteral("folioKind"), QStringLiteral("artworkMeta")},
            {QStringLiteral("artworkId"), artwork.id},
            {QStringLiteral("updatedAt"), FolioDateCodec::toIsoString(artwork.updatedAt)},
            {QStringLiteral("folioSchema"), QString::number(PortableArtwork::CurrentSchemaVersion)}
        },
        existingMeta ? existingMeta->id : QString(),
        statusOut);
    if (!uploadedMeta.has_value()) return std::nullopt;

    return SyncedArtworkRecord{
        artwork.id,
        artwork.updatedAt,
        folder.id,
        uploadedMeta->id,
        artwork.coverPage() ? artwork.coverPage()->id : QString()
    };
}

std::optional<QPair<Artwork, bool>> LibrarySyncEngine::downloadArtwork(
    const QString& artworkId,
    const DriveFile& folder,
    const DriveFile& metaFile,
    const std::optional<PortableArtwork>& prefetchedPortable,
    const QVector<DriveFile>& children,
    const Artwork* existingLocal,
    const LibraryStorage& storage,
    DriveCallResult* statusOut) const {
    Q_UNUSED(folder)
    std::optional<PortableArtwork> portable = prefetchedPortable;
    if (!portable.has_value()) {
        const auto data = m_transport.downloadData(metaFile.id, statusOut);
        if (!data.has_value()) return std::nullopt;
        const QJsonDocument doc = QJsonDocument::fromJson(*data);
        if (!doc.isObject()) {
            if (statusOut) *statusOut = {false, false, 0, QStringLiteral("artwork.json の解析に失敗しました。")};
            return std::nullopt;
        }
        portable = PortableArtwork::fromJson(doc.object());
        if (!portable.has_value()) {
            if (statusOut) *statusOut = {false, false, 0, QStringLiteral("artwork.json の形式が不正です。")};
            return std::nullopt;
        }
    }

    QMap<QString, DriveFile> byPageId;
    QMap<QString, DriveFile> byName;
    for (const DriveFile& f : children) {
        if (f.isFolder() || f.id == metaFile.id) continue;
        const QString pid = FolioUuid::normalize(f.appProperties.value(QStringLiteral("pageId")));
        if (!pid.isEmpty()) byPageId.insert(pid, f);
        byName.insert(f.name, f);
    }

    QSet<QString> keptFileNames;
    QVector<ArtworkPage> normalizedPages;
    for (ArtworkPage page : portable->pages) {
        const QString fileName = remoteFileName(page);
        page.relativePath = QStringLiteral("Artworks/%1/%2").arg(artworkId, fileName);
        keptFileNames.insert(fileName);

        const QString localPath = storage.filePathForPage(page);
        const QFileInfo fi(localPath);
        bool needsDownload = true;
        if (fi.exists()) {
            if (page.fileSizeBytes > 0) {
                needsDownload = (fi.size() != page.fileSizeBytes);
            } else {
                needsDownload = false;
            }
        }

        if (needsDownload) {
            const QString normPid = FolioUuid::normalize(page.id);
            const DriveFile* remotePage = nullptr;
            if (byPageId.contains(normPid)) remotePage = &byPageId[normPid];
            else if (byName.contains(fileName)) remotePage = &byName[fileName];

            if (remotePage) {
                const auto bytes = m_transport.downloadData(remotePage->id, statusOut);
                if (!bytes.has_value()) return std::nullopt;
                const QString savedPath = storage.writeSyncedPageData(*bytes, artworkId, page, nullptr);
                if (page.fileSizeBytes == 0) {
                    page.fileSizeBytes = bytes->size();
                }
                if ((page.pixelWidth == 0 || page.pixelHeight == 0) && !savedPath.isEmpty()) {
                    const QSize dims = ThumbnailCache::readPixelDimensions(savedPath);
                    page.pixelWidth = dims.width();
                    page.pixelHeight = dims.height();
                }
            }
        }
        normalizedPages.append(page);
    }

    // Remove stale local page files removed remotely
    const QDir artworkDir(QDir(storage.artworksDirectoryPath()).filePath(artworkId));
    if (artworkDir.exists()) {
        const QStringList entries = artworkDir.entryList(QDir::Files | QDir::NoDotAndDotDot);
        for (const QString& entry : entries) {
            if (!keptFileNames.contains(entry)) {
                const QString removePath = artworkDir.filePath(entry);
                ThumbnailCache::shared().invalidatePath(removePath);
                QFile::remove(removePath);
            }
        }
    }

    const QString existingCoverId = (existingLocal && existingLocal->coverPage())
        ? existingLocal->coverPage()->id
        : QString();
    const QString newCoverId = normalizedPages.isEmpty() ? QString() : normalizedPages.first().id;
    const bool sameCover = !existingCoverId.isEmpty() && existingCoverId == newCoverId;
    const std::optional<VisualAnalysis> preserved = (sameCover && existingLocal)
        ? existingLocal->visualAnalysis
        : std::nullopt;

    Artwork result = portable->toArtwork(preserved);
    result.pages = normalizedPages;
    const bool needsIndex = !result.visualAnalysis.has_value() && result.coverPage() != nullptr;
    return QPair<Artwork, bool>{result, needsIndex};
}

} // namespace folio
