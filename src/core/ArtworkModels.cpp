#include "core/ArtworkModels.hpp"

#include <QDataStream>
#include <QTimeZone>

namespace folio {

QString SidebarFilter::keyString() const {
    switch (type) {
    case SidebarFilterType::All: return QStringLiteral("all");
    case SidebarFilterType::Favorites: return QStringLiteral("favorites");
    case SidebarFilterType::Original: return QStringLiteral("original");
    case SidebarFilterType::Derivative: return QStringLiteral("derivative");
    case SidebarFilterType::MultiPage: return QStringLiteral("multiPage");
    case SidebarFilterType::Tag: return QStringLiteral("tag:") + value;
    case SidebarFilterType::Character: return QStringLiteral("character:") + value;
    case SidebarFilterType::Artist: return QStringLiteral("artist:") + value;
    case SidebarFilterType::Series: return QStringLiteral("series:") + value;
    case SidebarFilterType::Trash: return QStringLiteral("trash");
    }
    return QStringLiteral("all");
}

QString FolioUuid::create() {
    return QUuid::createUuid().toString(QUuid::WithoutBraces).toUpper();
}

QString FolioUuid::normalize(const QString& raw) {
    const QUuid parsed = QUuid::fromString(raw.trimmed());
    if (parsed.isNull()) {
        return {};
    }
    return parsed.toString(QUuid::WithoutBraces).toUpper();
}

bool FolioUuid::isValid(const QString& raw) {
    return !QUuid::fromString(raw.trimmed()).isNull();
}

QString FolioDateCodec::toIsoString(const QDateTime& dt) {
    QDateTime utc = dt.isValid() ? dt.toUTC() : QDateTime::currentDateTimeUtc();
    return utc.toString(Qt::ISODateWithMs);
}

QDateTime FolioDateCodec::fromIsoString(const QString& str) {
    const QString trimmed = str.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    QDateTime dt = QDateTime::fromString(trimmed, Qt::ISODateWithMs);
    if (!dt.isValid()) {
        dt = QDateTime::fromString(trimmed, Qt::ISODate);
    }
    if (dt.isValid()) {
        return dt.toUTC();
    }
    return {};
}

QString workKindToJson(WorkKind kind) {
    return kind == WorkKind::Derivative ? QStringLiteral("derivative") : QStringLiteral("original");
}

WorkKind workKindFromJson(const QString& raw) {
    return raw.trimmed().compare(QStringLiteral("derivative"), Qt::CaseInsensitive) == 0
        ? WorkKind::Derivative
        : WorkKind::Original;
}

QString workKindDisplayName(WorkKind kind) {
    return kind == WorkKind::Derivative ? QStringLiteral("二次創作") : QStringLiteral("オリジナル");
}

QString mediaKindToTag(ArtworkMediaKind kind) {
    return kind == ArtworkMediaKind::Manga ? QStringLiteral("漫画") : QStringLiteral("イラスト");
}

QString mediaKindDisplayName(ArtworkMediaKind kind) {
    return mediaKindToTag(kind);
}

QString mediaKindFilterToString(MediaKindFilter filter) {
    switch (filter) {
    case MediaKindFilter::All: return QStringLiteral("all");
    case MediaKindFilter::Illustration: return QStringLiteral("illustration");
    case MediaKindFilter::Manga: return QStringLiteral("manga");
    }
    return QStringLiteral("all");
}

MediaKindFilter mediaKindFilterFromString(const QString& raw) {
    const QString lower = raw.trimmed().toLower();
    if (lower == QStringLiteral("illustration")) return MediaKindFilter::Illustration;
    if (lower == QStringLiteral("manga")) return MediaKindFilter::Manga;
    return MediaKindFilter::All;
}

QString sortOrderToString(SortOrder order) {
    switch (order) {
    case SortOrder::Newest: return QStringLiteral("newest");
    case SortOrder::Oldest: return QStringLiteral("oldest");
    case SortOrder::TitleAscending: return QStringLiteral("titleAscending");
    case SortOrder::ArtistAscending: return QStringLiteral("artistAscending");
    }
    return QStringLiteral("newest");
}

SortOrder sortOrderFromString(const QString& raw) {
    const QString trimmed = raw.trimmed();
    if (trimmed == QStringLiteral("oldest")) return SortOrder::Oldest;
    if (trimmed == QStringLiteral("titleAscending")) return SortOrder::TitleAscending;
    if (trimmed == QStringLiteral("artistAscending")) return SortOrder::ArtistAscending;
    return SortOrder::Newest;
}

QString viewerLayoutToString(ViewerLayoutMode mode) {
    switch (mode) {
    case ViewerLayoutMode::VerticalScroll: return QStringLiteral("verticalScroll");
    case ViewerLayoutMode::TwoPage: return QStringLiteral("twoPage");
    case ViewerLayoutMode::SinglePage:
    default: return QStringLiteral("singlePage");
    }
}

ViewerLayoutMode viewerLayoutFromString(const QString& raw) {
    const QString trimmed = raw.trimmed();
    if (trimmed == QStringLiteral("verticalScroll")) return ViewerLayoutMode::VerticalScroll;
    if (trimmed == QStringLiteral("twoPage")) return ViewerLayoutMode::TwoPage;
    return ViewerLayoutMode::SinglePage;
}

QString readingDirectionToString(ReadingDirection dir) {
    return dir == ReadingDirection::Rtl ? QStringLiteral("rtl") : QStringLiteral("ltr");
}

ReadingDirection readingDirectionFromString(const QString& raw) {
    return raw.trimmed().compare(QStringLiteral("rtl"), Qt::CaseInsensitive) == 0
        ? ReadingDirection::Rtl
        : ReadingDirection::Ltr;
}

QUrl SourceLink::parsedUrl() const {
    const QString trimmed = urlString.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    if (trimmed.contains(QStringLiteral("://"))) {
        return QUrl::fromUserInput(trimmed);
    }
    return QUrl::fromUserInput(QStringLiteral("https://") + trimmed);
}

QString SourceLink::platformName() const {
    if (!label.trimmed().isEmpty()) {
        return label.trimmed();
    }
    const QUrl url = parsedUrl();
    const QString host = url.host().toLower();
    if (host.isEmpty()) {
        return QStringLiteral("リンク");
    }
    const QString cleanHost = host.startsWith(QStringLiteral("www.")) ? host.mid(4) : host;
    if (cleanHost.contains(QStringLiteral("pixiv.net"))) return QStringLiteral("pixiv");
    if (cleanHost == QStringLiteral("x.com") || cleanHost.contains(QStringLiteral("twitter.com"))) return QStringLiteral("X");
    if (cleanHost.contains(QStringLiteral("bsky.app"))) return QStringLiteral("Bluesky");
    if (cleanHost.contains(QStringLiteral("fanbox.cc"))) return QStringLiteral("FANBOX");
    if (cleanHost.contains(QStringLiteral("fantia.jp"))) return QStringLiteral("Fantia");
    if (cleanHost.contains(QStringLiteral("skeb.jp"))) return QStringLiteral("Skeb");
    if (cleanHost.contains(QStringLiteral("booth.pm"))) return QStringLiteral("BOOTH");
    if (cleanHost.contains(QStringLiteral("artstation.com"))) return QStringLiteral("ArtStation");
    if (cleanHost.contains(QStringLiteral("misskey"))) return QStringLiteral("Misskey");
    if (cleanHost.contains(QStringLiteral("deviantart.com"))) return QStringLiteral("DeviantArt");
    return cleanHost;
}

QJsonObject SourceLink::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id.isEmpty() ? FolioUuid::create() : id);
    obj.insert(QStringLiteral("urlString"), urlString.trimmed());
    if (!label.trimmed().isEmpty()) {
        obj.insert(QStringLiteral("label"), label.trimmed());
    }
    return obj;
}

SourceLink SourceLink::fromJson(const QJsonObject& obj) {
    SourceLink link;
    link.id = FolioUuid::normalize(obj.value(QStringLiteral("id")).toString());
    if (link.id.isEmpty()) {
        link.id = FolioUuid::create();
    }
    link.urlString = obj.value(QStringLiteral("urlString")).toString().trimmed();
    link.label = obj.value(QStringLiteral("label")).toString().trimmed();
    return link;
}

QJsonObject ArtworkPage::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id.isEmpty() ? FolioUuid::create() : id);
    QString normalizedPath = relativePath;
    normalizedPath.replace(QLatin1Char('\\'), QLatin1Char('/'));
    obj.insert(QStringLiteral("relativePath"), normalizedPath);
    obj.insert(QStringLiteral("originalFileName"), originalFileName);
    obj.insert(QStringLiteral("pixelWidth"), pixelWidth);
    obj.insert(QStringLiteral("pixelHeight"), pixelHeight);
    obj.insert(QStringLiteral("fileSizeBytes"), static_cast<qint64>(fileSizeBytes));
    return obj;
}

ArtworkPage ArtworkPage::fromJson(const QJsonObject& obj) {
    ArtworkPage page;
    page.id = FolioUuid::normalize(obj.value(QStringLiteral("id")).toString());
    if (page.id.isEmpty()) {
        page.id = FolioUuid::create();
    }
    page.relativePath = obj.value(QStringLiteral("relativePath")).toString().replace(QLatin1Char('\\'), QLatin1Char('/'));
    page.originalFileName = obj.value(QStringLiteral("originalFileName")).toString();
    page.pixelWidth = obj.value(QStringLiteral("pixelWidth")).toInt(0);
    page.pixelHeight = obj.value(QStringLiteral("pixelHeight")).toInt(0);
    page.fileSizeBytes = static_cast<qint64>(obj.value(QStringLiteral("fileSizeBytes")).toDouble(0));
    return page;
}

QByteArray VisualAnalysis::featureBlob() const {
    if (featureVector.isEmpty()) {
        return {};
    }
    QByteArray out;
    out.resize(static_cast<int>(featureVector.size() * sizeof(float)));
    memcpy(out.data(), featureVector.constData(), static_cast<size_t>(out.size()));
    return out;
}

QVector<float> VisualAnalysis::vectorFromBlob(const QByteArray& blob) {
    if (blob.isEmpty() || (blob.size() % static_cast<int>(sizeof(float))) != 0) {
        return {};
    }
    const int count = blob.size() / static_cast<int>(sizeof(float));
    QVector<float> vec(count);
    memcpy(vec.data(), blob.constData(), static_cast<size_t>(blob.size()));
    return vec;
}

const ArtworkPage* Artwork::coverPage() const {
    return pages.isEmpty() ? nullptr : &pages.first();
}

QString Artwork::displayTitle() const {
    const QString trimmed = title.trimmed();
    return trimmed.isEmpty() ? QStringLiteral("無題") : trimmed;
}

QString Artwork::displayArtist() const {
    const QString trimmed = artist.trimmed();
    return trimmed.isEmpty() ? QStringLiteral("作者未設定") : trimmed;
}

bool Artwork::isReservedMediaTag(const QString& tag) {
    return tag == QStringLiteral("イラスト") || tag == QStringLiteral("漫画");
}

ArtworkMediaKind Artwork::mediaKind() const {
    return tags.contains(QStringLiteral("漫画")) ? ArtworkMediaKind::Manga : ArtworkMediaKind::Illustration;
}

QStringList Artwork::userVisibleTags() const {
    QStringList visible;
    for (const QString& tag : tags) {
        if (!isReservedMediaTag(tag)) {
            visible.append(tag);
        }
    }
    return visible;
}

void Artwork::setMediaKind(ArtworkMediaKind kind) {
    QStringList filtered;
    for (const QString& tag : tags) {
        if (!isReservedMediaTag(tag)) {
            filtered.append(tag);
        }
    }
    filtered.append(mediaKindToTag(kind));
    tags = filtered;
}

static QStringList readStringArray(const QJsonValue& val) {
    QStringList out;
    const QJsonArray arr = val.toArray();
    for (const QJsonValue& v : arr) {
        const QString s = v.toString();
        if (!s.isEmpty()) {
            out.append(s);
        }
    }
    return out;
}

static QJsonArray writeStringArray(const QStringList& list) {
    QJsonArray arr;
    for (const QString& s : list) {
        arr.append(s);
    }
    return arr;
}

QJsonObject Artwork::toLocalJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("title"), title);
    obj.insert(QStringLiteral("artist"), artist);
    obj.insert(QStringLiteral("workKind"), workKindToJson(workKind));
    obj.insert(QStringLiteral("sourceSeries"), sourceSeries);
    obj.insert(QStringLiteral("characters"), writeStringArray(characters));
    obj.insert(QStringLiteral("tags"), writeStringArray(tags));

    QJsonArray linkArr;
    for (const auto& link : sourceLinks) {
        linkArr.append(link.toJson());
    }
    obj.insert(QStringLiteral("sourceLinks"), linkArr);

    QJsonArray pageArr;
    for (const auto& page : pages) {
        pageArr.append(page.toJson());
    }
    obj.insert(QStringLiteral("pages"), pageArr);

    obj.insert(QStringLiteral("note"), note);
    obj.insert(QStringLiteral("isFavorite"), isFavorite);
    obj.insert(QStringLiteral("createdAt"), FolioDateCodec::toIsoString(createdAt));
    obj.insert(QStringLiteral("updatedAt"), FolioDateCodec::toIsoString(updatedAt));
    return obj;
}

Artwork Artwork::fromLocalJson(const QJsonObject& obj) {
    Artwork art;
    art.id = FolioUuid::normalize(obj.value(QStringLiteral("id")).toString());
    if (art.id.isEmpty()) {
        art.id = FolioUuid::create();
    }
    art.title = obj.value(QStringLiteral("title")).toString();
    art.artist = obj.value(QStringLiteral("artist")).toString();
    art.workKind = workKindFromJson(obj.value(QStringLiteral("workKind")).toString());
    art.sourceSeries = obj.value(QStringLiteral("sourceSeries")).toString();
    art.characters = readStringArray(obj.value(QStringLiteral("characters")));
    art.tags = readStringArray(obj.value(QStringLiteral("tags")));

    for (const QJsonValue& v : obj.value(QStringLiteral("sourceLinks")).toArray()) {
        if (v.isObject()) {
            art.sourceLinks.append(SourceLink::fromJson(v.toObject()));
        }
    }
    for (const QJsonValue& v : obj.value(QStringLiteral("pages")).toArray()) {
        if (v.isObject()) {
            art.pages.append(ArtworkPage::fromJson(v.toObject()));
        }
    }

    art.note = obj.value(QStringLiteral("note")).toString();
    art.isFavorite = obj.value(QStringLiteral("isFavorite")).toBool(false);
    art.createdAt = FolioDateCodec::fromIsoString(obj.value(QStringLiteral("createdAt")).toString());
    if (!art.createdAt.isValid()) art.createdAt = QDateTime::currentDateTimeUtc();
    art.updatedAt = FolioDateCodec::fromIsoString(obj.value(QStringLiteral("updatedAt")).toString());
    if (!art.updatedAt.isValid()) art.updatedAt = art.createdAt;
    return art;
}

PortableArtwork PortableArtwork::fromArtwork(const Artwork& artwork) {
    PortableArtwork p;
    p.schemaVersion = CurrentSchemaVersion;
    p.id = FolioUuid::normalize(artwork.id);
    if (p.id.isEmpty()) p.id = FolioUuid::create();
    p.title = artwork.title;
    p.artist = artwork.artist;
    p.workKind = artwork.workKind;
    p.sourceSeries = artwork.sourceSeries;
    p.characters = artwork.characters;
    p.tags = artwork.tags;
    p.sourceLinks = artwork.sourceLinks;
    p.pages.reserve(artwork.pages.size());
    for (ArtworkPage page : artwork.pages) {
        page.relativePath.replace(QLatin1Char('\\'), QLatin1Char('/'));
        p.pages.append(page);
    }
    p.note = artwork.note;
    p.isFavorite = artwork.isFavorite;
    p.createdAt = artwork.createdAt;
    p.updatedAt = artwork.updatedAt;
    return p;
}

Artwork PortableArtwork::toArtwork(const std::optional<VisualAnalysis>& preservedAnalysis) const {
    Artwork art;
    art.id = id;
    art.title = title;
    art.artist = artist;
    art.workKind = workKind;
    art.sourceSeries = sourceSeries;
    art.characters = characters;
    art.tags = tags;
    art.sourceLinks = sourceLinks;
    art.pages = pages;
    art.note = note;
    art.isFavorite = isFavorite;
    art.createdAt = createdAt;
    art.updatedAt = updatedAt;
    art.visualAnalysis = preservedAnalysis;
    return art;
}

QJsonObject PortableArtwork::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("schemaVersion"), schemaVersion);
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("title"), title);
    obj.insert(QStringLiteral("artist"), artist);
    obj.insert(QStringLiteral("workKind"), workKindToJson(workKind));
    obj.insert(QStringLiteral("sourceSeries"), sourceSeries);
    obj.insert(QStringLiteral("characters"), writeStringArray(characters));
    obj.insert(QStringLiteral("tags"), writeStringArray(tags));

    QJsonArray linkArr;
    for (const auto& link : sourceLinks) {
        linkArr.append(link.toJson());
    }
    obj.insert(QStringLiteral("sourceLinks"), linkArr);

    QJsonArray pageArr;
    for (const auto& page : pages) {
        pageArr.append(page.toJson());
    }
    obj.insert(QStringLiteral("pages"), pageArr);

    obj.insert(QStringLiteral("note"), note);
    obj.insert(QStringLiteral("isFavorite"), isFavorite);
    obj.insert(QStringLiteral("createdAt"), FolioDateCodec::toIsoString(createdAt));
    obj.insert(QStringLiteral("updatedAt"), FolioDateCodec::toIsoString(updatedAt));
    return obj;
}

std::optional<PortableArtwork> PortableArtwork::fromJson(const QJsonObject& obj) {
    const QString normId = FolioUuid::normalize(obj.value(QStringLiteral("id")).toString());
    if (normId.isEmpty()) {
        return std::nullopt;
    }
    PortableArtwork p;
    p.schemaVersion = obj.value(QStringLiteral("schemaVersion")).toInt(CurrentSchemaVersion);
    p.id = normId;
    p.title = obj.value(QStringLiteral("title")).toString();
    p.artist = obj.value(QStringLiteral("artist")).toString();
    p.workKind = workKindFromJson(obj.value(QStringLiteral("workKind")).toString());
    p.sourceSeries = obj.value(QStringLiteral("sourceSeries")).toString();
    p.characters = readStringArray(obj.value(QStringLiteral("characters")));
    p.tags = readStringArray(obj.value(QStringLiteral("tags")));

    for (const QJsonValue& v : obj.value(QStringLiteral("sourceLinks")).toArray()) {
        if (v.isObject()) {
            p.sourceLinks.append(SourceLink::fromJson(v.toObject()));
        }
    }
    for (const QJsonValue& v : obj.value(QStringLiteral("pages")).toArray()) {
        if (v.isObject()) {
            p.pages.append(ArtworkPage::fromJson(v.toObject()));
        }
    }
    p.note = obj.value(QStringLiteral("note")).toString();
    p.isFavorite = obj.value(QStringLiteral("isFavorite")).toBool(false);
    p.createdAt = FolioDateCodec::fromIsoString(obj.value(QStringLiteral("createdAt")).toString());
    if (!p.createdAt.isValid()) p.createdAt = QDateTime::currentDateTimeUtc();
    p.updatedAt = FolioDateCodec::fromIsoString(obj.value(QStringLiteral("updatedAt")).toString());
    if (!p.updatedAt.isValid()) p.updatedAt = p.createdAt;
    return p;
}

QJsonObject SyncManifest::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("schemaVersion"), schemaVersion);
    obj.insert(QStringLiteral("createdAt"), FolioDateCodec::toIsoString(createdAt));
    obj.insert(QStringLiteral("updatedAt"), FolioDateCodec::toIsoString(updatedAt));
    obj.insert(QStringLiteral("lastDevicePlatform"), lastDevicePlatform);
    return obj;
}

SyncManifest SyncManifest::fromJson(const QJsonObject& obj) {
    SyncManifest m;
    m.schemaVersion = obj.value(QStringLiteral("schemaVersion")).toInt(PortableArtwork::CurrentSchemaVersion);
    m.createdAt = FolioDateCodec::fromIsoString(obj.value(QStringLiteral("createdAt")).toString());
    if (!m.createdAt.isValid()) m.createdAt = QDateTime::currentDateTimeUtc();
    m.updatedAt = FolioDateCodec::fromIsoString(obj.value(QStringLiteral("updatedAt")).toString());
    if (!m.updatedAt.isValid()) m.updatedAt = m.createdAt;
    const QString platform = obj.value(QStringLiteral("lastDevicePlatform")).toString().trimmed();
    m.lastDevicePlatform = platform.isEmpty() ? QStringLiteral("linux") : platform;
    return m;
}

QJsonObject ArtworkTombstone::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("schemaVersion"), schemaVersion);
    obj.insert(QStringLiteral("artworkId"), artworkId);
    obj.insert(QStringLiteral("deletedAt"), FolioDateCodec::toIsoString(deletedAt));
    obj.insert(QStringLiteral("deletedByDeviceId"), deletedByDeviceId);
    return obj;
}

std::optional<ArtworkTombstone> ArtworkTombstone::fromJson(const QJsonObject& obj) {
    const QString normId = FolioUuid::normalize(obj.value(QStringLiteral("artworkId")).toString());
    if (normId.isEmpty()) {
        return std::nullopt;
    }
    ArtworkTombstone t;
    t.schemaVersion = obj.value(QStringLiteral("schemaVersion")).toInt(PortableArtwork::CurrentSchemaVersion);
    t.artworkId = normId;
    t.deletedAt = FolioDateCodec::fromIsoString(obj.value(QStringLiteral("deletedAt")).toString());
    if (!t.deletedAt.isValid()) t.deletedAt = QDateTime::currentDateTimeUtc();
    t.deletedByDeviceId = obj.value(QStringLiteral("deletedByDeviceId")).toString();
    return t;
}

QJsonObject SyncedArtworkRecord::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("artworkId"), artworkId);
    obj.insert(QStringLiteral("lastSyncedUpdatedAt"), FolioDateCodec::toIsoString(lastSyncedUpdatedAt));
    if (!driveFolderId.isEmpty()) obj.insert(QStringLiteral("driveFolderId"), driveFolderId);
    if (!driveMetadataFileId.isEmpty()) obj.insert(QStringLiteral("driveMetadataFileId"), driveMetadataFileId);
    if (!coverPageId.isEmpty()) obj.insert(QStringLiteral("coverPageId"), coverPageId);
    return obj;
}

std::optional<SyncedArtworkRecord> SyncedArtworkRecord::fromJson(const QJsonObject& obj) {
    const QString normId = FolioUuid::normalize(obj.value(QStringLiteral("artworkId")).toString());
    if (normId.isEmpty()) {
        return std::nullopt;
    }
    SyncedArtworkRecord rec;
    rec.artworkId = normId;
    rec.lastSyncedUpdatedAt = FolioDateCodec::fromIsoString(obj.value(QStringLiteral("lastSyncedUpdatedAt")).toString());
    rec.driveFolderId = obj.value(QStringLiteral("driveFolderId")).toString();
    rec.driveMetadataFileId = obj.value(QStringLiteral("driveMetadataFileId")).toString();
    rec.coverPageId = FolioUuid::normalize(obj.value(QStringLiteral("coverPageId")).toString());
    return rec;
}

std::optional<SyncedArtworkRecord> SyncState::recordFor(const QString& artworkId) const {
    const QString key = FolioUuid::normalize(artworkId);
    if (key.isEmpty()) return std::nullopt;
    auto it = syncedArtworks.constFind(key);
    if (it != syncedArtworks.constEnd()) return it.value();
    return std::nullopt;
}

void SyncState::setRecord(const SyncedArtworkRecord& record) {
    const QString key = FolioUuid::normalize(record.artworkId);
    if (key.isEmpty()) return;
    SyncedArtworkRecord normalized = record;
    normalized.artworkId = key;
    syncedArtworks.insert(key, normalized);
}

void SyncState::removeRecord(const QString& artworkId) {
    const QString key = FolioUuid::normalize(artworkId);
    if (!key.isEmpty()) syncedArtworks.remove(key);
}

std::optional<QDateTime> SyncState::pendingDeletionDate(const QString& artworkId) const {
    const QString key = FolioUuid::normalize(artworkId);
    if (key.isEmpty()) return std::nullopt;
    auto it = pendingDeletions.constFind(key);
    if (it != pendingDeletions.constEnd()) return it.value();
    return std::nullopt;
}

void SyncState::markPendingDeletion(const QString& artworkId, const QDateTime& at) {
    const QString key = FolioUuid::normalize(artworkId);
    if (!key.isEmpty()) {
        pendingDeletions.insert(key, at.toUTC());
    }
}

void SyncState::clearPendingDeletion(const QString& artworkId) {
    const QString key = FolioUuid::normalize(artworkId);
    if (!key.isEmpty()) {
        pendingDeletions.remove(key);
    }
}

QJsonObject SyncState::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("deviceId"), deviceId.isEmpty() ? FolioUuid::create() : deviceId);
    if (!rootFolderId.isEmpty()) obj.insert(QStringLiteral("rootFolderId"), rootFolderId);
    if (!artworksFolderId.isEmpty()) obj.insert(QStringLiteral("artworksFolderId"), artworksFolderId);
    if (!tombstonesFolderId.isEmpty()) obj.insert(QStringLiteral("tombstonesFolderId"), tombstonesFolderId);
    if (lastSyncedAt.has_value() && lastSyncedAt->isValid()) {
        obj.insert(QStringLiteral("lastSyncedAt"), FolioDateCodec::toIsoString(*lastSyncedAt));
    }

    QJsonObject syncedObj;
    for (auto it = syncedArtworks.constBegin(); it != syncedArtworks.constEnd(); ++it) {
        syncedObj.insert(it.key(), it.value().toJson());
    }
    obj.insert(QStringLiteral("syncedArtworks"), syncedObj);

    QJsonObject pendingObj;
    for (auto it = pendingDeletions.constBegin(); it != pendingDeletions.constEnd(); ++it) {
        pendingObj.insert(it.key(), FolioDateCodec::toIsoString(it.value()));
    }
    obj.insert(QStringLiteral("pendingDeletions"), pendingObj);
    return obj;
}

SyncState SyncState::fromJson(const QJsonObject& obj) {
    SyncState st;
    st.deviceId = obj.value(QStringLiteral("deviceId")).toString().trimmed();
    if (st.deviceId.isEmpty()) {
        st.deviceId = FolioUuid::create();
    }
    st.rootFolderId = obj.value(QStringLiteral("rootFolderId")).toString();
    st.artworksFolderId = obj.value(QStringLiteral("artworksFolderId")).toString();
    st.tombstonesFolderId = obj.value(QStringLiteral("tombstonesFolderId")).toString();
    if (obj.contains(QStringLiteral("lastSyncedAt"))) {
        const QDateTime dt = FolioDateCodec::fromIsoString(obj.value(QStringLiteral("lastSyncedAt")).toString());
        if (dt.isValid()) st.lastSyncedAt = dt;
    }

    const QJsonObject syncedObj = obj.value(QStringLiteral("syncedArtworks")).toObject();
    for (auto it = syncedObj.constBegin(); it != syncedObj.constEnd(); ++it) {
        if (it.value().isObject()) {
            if (auto rec = SyncedArtworkRecord::fromJson(it.value().toObject())) {
                st.syncedArtworks.insert(rec->artworkId, *rec);
            }
        }
    }

    const QJsonObject pendingObj = obj.value(QStringLiteral("pendingDeletions")).toObject();
    for (auto it = pendingObj.constBegin(); it != pendingObj.constEnd(); ++it) {
        const QString key = FolioUuid::normalize(it.key());
        const QDateTime dt = FolioDateCodec::fromIsoString(it.value().toString());
        if (!key.isEmpty() && dt.isValid()) {
            st.pendingDeletions.insert(key, dt);
        }
    }
    return st;
}

bool GoogleAuthTokens::isAccessTokenExpired() const {
    if (!expiresAt.isValid()) return true;
    return QDateTime::currentDateTimeUtc().addSecs(60) >= expiresAt.toUTC();
}

QJsonObject GoogleAuthTokens::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("accessToken"), accessToken);
    if (!refreshToken.isEmpty()) obj.insert(QStringLiteral("refreshToken"), refreshToken);
    obj.insert(QStringLiteral("expiresAt"), FolioDateCodec::toIsoString(expiresAt));
    obj.insert(QStringLiteral("tokenType"), tokenType);
    if (!scope.isEmpty()) obj.insert(QStringLiteral("scope"), scope);
    if (!userEmail.isEmpty()) obj.insert(QStringLiteral("userEmail"), userEmail);
    if (!userName.isEmpty()) obj.insert(QStringLiteral("userName"), userName);
    return obj;
}

std::optional<GoogleAuthTokens> GoogleAuthTokens::fromJson(const QJsonObject& obj) {
    const QString token = obj.value(QStringLiteral("accessToken")).toString();
    if (token.isEmpty()) {
        return std::nullopt;
    }
    GoogleAuthTokens t;
    t.accessToken = token;
    t.refreshToken = obj.value(QStringLiteral("refreshToken")).toString();
    t.expiresAt = FolioDateCodec::fromIsoString(obj.value(QStringLiteral("expiresAt")).toString());
    t.tokenType = obj.value(QStringLiteral("tokenType")).toString(QStringLiteral("Bearer"));
    t.scope = obj.value(QStringLiteral("scope")).toString();
    t.userEmail = obj.value(QStringLiteral("userEmail")).toString();
    t.userName = obj.value(QStringLiteral("userName")).toString();
    return t;
}

QJsonObject GoogleSyncConfig::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("clientID"), clientID.trimmed());
    obj.insert(QStringLiteral("clientSecret"), clientSecret.trimmed());
    obj.insert(QStringLiteral("autoSyncEnabled"), autoSyncEnabled);
    return obj;
}

GoogleSyncConfig GoogleSyncConfig::fromJson(const QJsonObject& obj) {
    GoogleSyncConfig c;
    c.clientID = obj.value(QStringLiteral("clientID")).toString().trimmed();
    if (c.clientID.isEmpty()) {
        c.clientID = obj.value(QStringLiteral("clientId")).toString().trimmed();
    }
    c.clientSecret = obj.value(QStringLiteral("clientSecret")).toString().trimmed();
    c.autoSyncEnabled = obj.value(QStringLiteral("autoSyncEnabled")).toBool(true);
    return c;
}

QJsonObject PixivSession::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("phpSessionID"), phpSessionID);
    obj.insert(QStringLiteral("cookieHeader"), cookieHeader);
    if (!userID.isEmpty()) obj.insert(QStringLiteral("userID"), userID);
    if (!userName.isEmpty()) obj.insert(QStringLiteral("userName"), userName);
    obj.insert(QStringLiteral("savedAt"), FolioDateCodec::toIsoString(savedAt));
    return obj;
}

std::optional<PixivSession> PixivSession::fromJson(const QJsonObject& obj) {
    const QString sid = obj.value(QStringLiteral("phpSessionID")).toString().trimmed();
    if (sid.isEmpty()) {
        return std::nullopt;
    }
    PixivSession s;
    s.phpSessionID = sid;
    s.cookieHeader = obj.value(QStringLiteral("cookieHeader")).toString().trimmed();
    s.userID = obj.value(QStringLiteral("userID")).toString().trimmed();
    s.userName = obj.value(QStringLiteral("userName")).toString().trimmed();
    s.savedAt = FolioDateCodec::fromIsoString(obj.value(QStringLiteral("savedAt")).toString());
    if (!s.savedAt.isValid()) s.savedAt = QDateTime::currentDateTimeUtc();
    return s;
}

QString SyncSummary::summaryText() const {
    QStringList parts;
    if (uploadedCount > 0) parts.append(QStringLiteral("アップロード %1件").arg(uploadedCount));
    if (downloadedCount > 0) parts.append(QStringLiteral("ダウンロード %1件").arg(downloadedCount));
    if (deletedLocallyCount > 0) parts.append(QStringLiteral("ローカル削除 %1件").arg(deletedLocallyCount));
    if (deletedRemotelyCount > 0) parts.append(QStringLiteral("Drive削除 %1件").arg(deletedRemotelyCount));
    if (parts.isEmpty()) {
        return QStringLiteral("変更はありませんでした（最新です）");
    }
    return parts.join(QStringLiteral(" / "));
}

QJsonObject TrashedArtwork::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("artwork"), artwork.toLocalJson());
    obj.insert(QStringLiteral("deletedAt"), FolioDateCodec::toIsoString(deletedAt));
    return obj;
}

std::optional<TrashedArtwork> TrashedArtwork::fromJson(const QJsonObject& obj) {
    const QJsonValue artVal = obj.value(QStringLiteral("artwork"));
    if (!artVal.isObject()) {
        return std::nullopt;
    }
    TrashedArtwork item;
    item.artwork = Artwork::fromLocalJson(artVal.toObject());
    item.deletedAt = FolioDateCodec::fromIsoString(obj.value(QStringLiteral("deletedAt")).toString());
    if (!item.deletedAt.isValid()) {
        item.deletedAt = QDateTime::currentDateTimeUtc();
    }
    return item;
}

} // namespace folio
