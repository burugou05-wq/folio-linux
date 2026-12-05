#pragma once

#include "core/ArtworkModels.hpp"
#include "network/GoogleDriveClient.hpp"
#include "storage/LibraryStorage.hpp"

#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

namespace folio {

struct SyncExecutionResult {
    bool ok = false;
    bool unauthorized = false;
    int statusCode = 0;
    QString errorMessage;
    QVector<Artwork> artworks;
    SyncState syncState;
    SyncSummary summary;
    QStringList artworkIdsNeedingVisualIndex;
};

class LibrarySyncEngine {
public:
    explicit LibrarySyncEngine(IGoogleDriveTransport& transport);

    SyncExecutionResult sync(
        const QVector<Artwork>& localArtworks,
        const SyncState& initialState,
        const LibraryStorage& storage,
        const std::function<void(const QString&)>& onProgress = nullptr) const;

private:
    IGoogleDriveTransport& m_transport;
    static constexpr qint64 DateEqualityToleranceMs = 50;

    static bool isNewer(const QDateTime& lhs, const QDateTime& rhs);
    static QString remoteFileName(const ArtworkPage& page);
    static QString mimeTypeForFileName(const QString& fileName);

    std::optional<SyncedArtworkRecord> uploadArtwork(
        const Artwork& artwork,
        const DriveFile* existingFolder,
        const QVector<DriveFile>& existingChildren,
        const QString& artworksFolderId,
        const LibraryStorage& storage,
        DriveCallResult* statusOut) const;

    std::optional<QPair<Artwork, bool>> downloadArtwork(
        const QString& artworkId,
        const DriveFile& folder,
        const DriveFile& metaFile,
        const std::optional<PortableArtwork>& prefetchedPortable,
        const QVector<DriveFile>& children,
        const Artwork* existingLocal,
        const LibraryStorage& storage,
        DriveCallResult* statusOut) const;
};

} // namespace folio
