#pragma once

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QUuid>
#include <QVector>

#include <optional>

namespace folio {

enum class WorkKind {
    Original,
    Derivative
};

enum class ArtworkMediaKind {
    Illustration,
    Manga
};

enum class MediaKindFilter {
    All,
    Illustration,
    Manga
};

enum class SearchMode {
    Unified,
    Text,
    Ai
};

enum class SortOrder {
    Newest,
    Oldest,
    TitleAscending,
    ArtistAscending
};

enum class ViewerLayoutMode {
    VerticalScroll,
    SinglePage,
    TwoPage
};

enum class ReadingDirection {
    Ltr,
    Rtl
};

enum class SidebarFilterType {
    All,
    Favorites,
    Original,
    Derivative,
    MultiPage,
    Tag,
    Character,
    Artist,
    Series,
    Trash
};

struct SidebarFilter {
    SidebarFilterType type = SidebarFilterType::All;
    QString value;

    bool operator==(const SidebarFilter& other) const = default;
    QString keyString() const;
};

struct FolioUuid {
    static QString create();
    static QString normalize(const QString& raw);
    static bool isValid(const QString& raw);
};

struct FolioDateCodec {
    static QString toIsoString(const QDateTime& dt);
    static QDateTime fromIsoString(const QString& str);
};

QString workKindToJson(WorkKind kind);
WorkKind workKindFromJson(const QString& raw);
QString workKindDisplayName(WorkKind kind);

QString mediaKindToTag(ArtworkMediaKind kind);
QString mediaKindDisplayName(ArtworkMediaKind kind);
QString mediaKindFilterToString(MediaKindFilter filter);
MediaKindFilter mediaKindFilterFromString(const QString& raw);

QString sortOrderToString(SortOrder order);
SortOrder sortOrderFromString(const QString& raw);

QString viewerLayoutToString(ViewerLayoutMode mode);
ViewerLayoutMode viewerLayoutFromString(const QString& raw);

QString readingDirectionToString(ReadingDirection dir);
ReadingDirection readingDirectionFromString(const QString& raw);

struct SourceLink {
    QString id;
    QString urlString;
    QString label;

    QUrl parsedUrl() const;
    QString platformName() const;

    QJsonObject toJson() const;
    static SourceLink fromJson(const QJsonObject& obj);

    bool operator==(const SourceLink& other) const = default;
};

struct ArtworkPage {
    QString id;
    QString relativePath;
    QString originalFileName;
    int pixelWidth = 0;
    int pixelHeight = 0;
    qint64 fileSizeBytes = 0;

    QJsonObject toJson() const;
    static ArtworkPage fromJson(const QJsonObject& obj);

    bool operator==(const ArtworkPage& other) const = default;
};

struct VisualAnalysis {
    QStringList labels;
    QStringList colorTags;
    double averageBrightness = 0.5;
    double averageSaturation = 0.5;
    QVector<float> featureVector;
    QString modelId;
    QDateTime analyzedAt;

    QByteArray featureBlob() const;
    static QVector<float> vectorFromBlob(const QByteArray& blob);

    bool operator==(const VisualAnalysis& other) const = default;
};

struct Artwork {
    QString id;
    QString title;
    QString artist;
    WorkKind workKind = WorkKind::Original;
    QString sourceSeries;
    QStringList characters;
    QStringList tags;
    QVector<SourceLink> sourceLinks;
    QVector<ArtworkPage> pages;
    QString note;
    bool isFavorite = false;
    QDateTime createdAt;
    QDateTime updatedAt;
    std::optional<VisualAnalysis> visualAnalysis;

    const ArtworkPage* coverPage() const;
    int pageCount() const { return static_cast<int>(pages.size()); }
    QString displayTitle() const;
    QString displayArtist() const;

    ArtworkMediaKind mediaKind() const;
    QStringList userVisibleTags() const;
    void setMediaKind(ArtworkMediaKind kind);

    static bool isReservedMediaTag(const QString& tag);

    QJsonObject toLocalJson() const;
    static Artwork fromLocalJson(const QJsonObject& obj);
};

struct PortableArtwork {
    static constexpr int CurrentSchemaVersion = 1;

    int schemaVersion = CurrentSchemaVersion;
    QString id;
    QString title;
    QString artist;
    WorkKind workKind = WorkKind::Original;
    QString sourceSeries;
    QStringList characters;
    QStringList tags;
    QVector<SourceLink> sourceLinks;
    QVector<ArtworkPage> pages;
    QString note;
    bool isFavorite = false;
    QDateTime createdAt;
    QDateTime updatedAt;

    static PortableArtwork fromArtwork(const Artwork& artwork);
    Artwork toArtwork(const std::optional<VisualAnalysis>& preservedAnalysis = std::nullopt) const;

    QJsonObject toJson() const;
    static std::optional<PortableArtwork> fromJson(const QJsonObject& obj);
};

struct SyncManifest {
    int schemaVersion = PortableArtwork::CurrentSchemaVersion;
    QDateTime createdAt;
    QDateTime updatedAt;
    QString lastDevicePlatform = QStringLiteral("linux");

    QJsonObject toJson() const;
    static SyncManifest fromJson(const QJsonObject& obj);
};

struct ArtworkTombstone {
    int schemaVersion = PortableArtwork::CurrentSchemaVersion;
    QString artworkId;
    QDateTime deletedAt;
    QString deletedByDeviceId;

    QJsonObject toJson() const;
    static std::optional<ArtworkTombstone> fromJson(const QJsonObject& obj);
};

struct SyncedArtworkRecord {
    QString artworkId;
    QDateTime lastSyncedUpdatedAt;
    QString driveFolderId;
    QString driveMetadataFileId;
    QString coverPageId;

    QJsonObject toJson() const;
    static std::optional<SyncedArtworkRecord> fromJson(const QJsonObject& obj);
};

struct SyncState {
    QString deviceId;
    QString rootFolderId;
    QString artworksFolderId;
    QString tombstonesFolderId;
    std::optional<QDateTime> lastSyncedAt;
    QMap<QString, SyncedArtworkRecord> syncedArtworks;
    QMap<QString, QDateTime> pendingDeletions;

    std::optional<SyncedArtworkRecord> recordFor(const QString& artworkId) const;
    void setRecord(const SyncedArtworkRecord& record);
    void removeRecord(const QString& artworkId);

    std::optional<QDateTime> pendingDeletionDate(const QString& artworkId) const;
    void markPendingDeletion(const QString& artworkId, const QDateTime& at = QDateTime::currentDateTimeUtc());
    void clearPendingDeletion(const QString& artworkId);

    QJsonObject toJson() const;
    static SyncState fromJson(const QJsonObject& obj);
};

struct GoogleAuthTokens {
    QString accessToken;
    QString refreshToken;
    QDateTime expiresAt;
    QString tokenType = QStringLiteral("Bearer");
    QString scope;
    QString userEmail;
    QString userName;

    bool isAccessTokenExpired() const;

    QJsonObject toJson() const;
    static std::optional<GoogleAuthTokens> fromJson(const QJsonObject& obj);
};

struct GoogleSyncConfig {
    QString clientID;
    QString clientSecret;
    bool autoSyncEnabled = true;

    bool isConfigured() const { return !clientID.trimmed().isEmpty(); }

    QJsonObject toJson() const;
    static GoogleSyncConfig fromJson(const QJsonObject& obj);

    bool operator==(const GoogleSyncConfig& other) const = default;
};

struct PixivSession {
    QString phpSessionID;
    QString cookieHeader;
    QString userID;
    QString userName;
    QDateTime savedAt;

    QJsonObject toJson() const;
    static std::optional<PixivSession> fromJson(const QJsonObject& obj);
};

struct SyncSummary {
    int uploadedCount = 0;
    int downloadedCount = 0;
    int deletedLocallyCount = 0;
    int deletedRemotelyCount = 0;
    int skippedCount = 0;
    QDateTime completedAt;

    QString summaryText() const;
};

struct ArtworkSearchResult {
    Artwork artwork;
    double score = 1.0;
    QStringList matchReasons;
};

struct CountedItem {
    QString name;
    int count = 0;

    bool operator==(const CountedItem& other) const = default;
};

struct TrashedArtwork {
    Artwork artwork;
    QDateTime deletedAt;

    QJsonObject toJson() const;
    static std::optional<TrashedArtwork> fromJson(const QJsonObject& obj);
};

} // namespace folio
