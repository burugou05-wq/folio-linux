#include "store/LibraryStore.hpp"
#include "core/NaturalSort.hpp"
#include "core/SuggestionHelper.hpp"
#include "core/ViewerGestureHelper.hpp"
#include "network/GoogleDriveClient.hpp"
#include "storage/ThumbnailCache.hpp"
#include "sync/LibrarySyncEngine.hpp"
#include "sync/SyncErrorFormatter.hpp"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QImage>
#include <QMetaObject>
#include <QMimeData>
#include <QPointer>
#include <QSettings>
#include <QTemporaryDir>
#include <QThread>

#include <algorithm>

namespace folio {

namespace {

QString localSettingsOrg() { return QStringLiteral("io.github.burugou05"); }
QString localSettingsApp() { return QStringLiteral("Folio"); }
constexpr int TrashRetentionDays = 30;
constexpr int MaxUndoEntries = 50;

QVariantList toVariantList(const QVector<CountedItem>& items) {
    QVariantList list;
    list.reserve(items.size());
    for (const auto& item : items) {
        list.append(QVariantMap{
            {QStringLiteral("name"), item.name},
            {QStringLiteral("count"), item.count}
        });
    }
    return list;
}

} // namespace

LibraryStore::LibraryStore(QString storageRootDir, QObject* parent)
    : QObject(parent)
    , m_storage(std::move(storageRootDir))
    , m_authService(m_storage, this)
    , m_pixivAuthService(m_storage, this)
    , m_syncState(m_storage.loadSyncState()) {
    m_autoSyncTimer.setSingleShot(true);
    m_autoSyncTimer.setInterval(2500);
    connect(&m_autoSyncTimer, &QTimer::timeout, this, [this]() {
        syncWithGoogleDrive(false);
    });

    m_searchDebounceTimer.setSingleShot(true);
    m_searchDebounceTimer.setInterval(90);
    connect(&m_searchDebounceTimer, &QTimer::timeout, this, [this]() {
        refreshFilteredResults();
    });

    loadUiSettings();
    loadLibrary();
}

LibraryStore::~LibraryStore() {
    if (m_linkCancelFlag) m_linkCancelFlag->store(true);
    if (m_indexCancelFlag) m_indexCancelFlag->store(true);
    if (m_modelDownloadCancelFlag) m_modelDownloadCancelFlag->store(true);
    if (!m_pendingStagingDirectory.isEmpty()) {
        QDir(m_pendingStagingDirectory).removeRecursively();
    }
}

void LibraryStore::loadUiSettings() {
    QSettings s(localSettingsOrg(), localSettingsApp());
    m_themePreference = s.value(QStringLiteral("ui/themePreference"), QStringLiteral("system")).toString();
    m_thumbnailSize = qBound(140.0, s.value(QStringLiteral("gallery/thumbnailSize"), 210.0).toDouble(), 320.0);
    m_sidebarWidth = qBound(200.0, s.value(QStringLiteral("ui/sidebarWidth"), 244.0).toDouble(), 360.0);

    m_savedWindowX = s.value(QStringLiteral("window/x"), -1).toInt();
    m_savedWindowY = s.value(QStringLiteral("window/y"), -1).toInt();
    m_savedWindowWidth = qBound(920, s.value(QStringLiteral("window/width"), 1320).toInt(), 8192);
    m_savedWindowHeight = qBound(600, s.value(QStringLiteral("window/height"), 840).toInt(), 8192);
    m_savedWindowMaximized = s.value(QStringLiteral("window/maximized"), false).toBool();

    m_viewerLayoutMode = viewerLayoutFromString(
        s.value(QStringLiteral("viewer/layoutMode"), QStringLiteral("singlePage")).toString());
    m_viewerReadingDirection = readingDirectionFromString(
        s.value(QStringLiteral("viewer/readingDirection"), QStringLiteral("ltr")).toString());
    m_inspectorVisible = s.value(QStringLiteral("viewer/inspectorVisible"), true).toBool();
    m_sortOrder = sortOrderFromString(s.value(QStringLiteral("gallery/sortOrder"), QStringLiteral("newest")).toString());

    m_sidebarLibraryExpanded = s.value(QStringLiteral("sidebar/libraryExpanded"), true).toBool();
    m_sidebarKindExpanded = s.value(QStringLiteral("sidebar/kindExpanded"), true).toBool();
    m_sidebarSeriesExpanded = s.value(QStringLiteral("sidebar/seriesExpanded"), true).toBool();
    m_sidebarCharactersExpanded = s.value(QStringLiteral("sidebar/charactersExpanded"), true).toBool();
    m_sidebarArtistsExpanded = s.value(QStringLiteral("sidebar/artistsExpanded"), true).toBool();
    m_sidebarTagsExpanded = s.value(QStringLiteral("sidebar/tagsExpanded"), true).toBool();
}

void LibraryStore::saveUiSettings() const {
    QSettings s(localSettingsOrg(), localSettingsApp());
    s.setValue(QStringLiteral("ui/themePreference"), m_themePreference);
    s.setValue(QStringLiteral("gallery/thumbnailSize"), m_thumbnailSize);
    s.setValue(QStringLiteral("ui/sidebarWidth"), m_sidebarWidth);
    s.setValue(QStringLiteral("viewer/layoutMode"), viewerLayoutToString(m_viewerLayoutMode));
    s.setValue(QStringLiteral("viewer/readingDirection"), readingDirectionToString(m_viewerReadingDirection));
    s.setValue(QStringLiteral("viewer/inspectorVisible"), m_inspectorVisible);
    s.setValue(QStringLiteral("gallery/sortOrder"), sortOrderToString(m_sortOrder));

    s.setValue(QStringLiteral("sidebar/libraryExpanded"), m_sidebarLibraryExpanded);
    s.setValue(QStringLiteral("sidebar/kindExpanded"), m_sidebarKindExpanded);
    s.setValue(QStringLiteral("sidebar/seriesExpanded"), m_sidebarSeriesExpanded);
    s.setValue(QStringLiteral("sidebar/charactersExpanded"), m_sidebarCharactersExpanded);
    s.setValue(QStringLiteral("sidebar/artistsExpanded"), m_sidebarArtistsExpanded);
    s.setValue(QStringLiteral("sidebar/tagsExpanded"), m_sidebarTagsExpanded);
}

void LibraryStore::saveWindowState(int x, int y, int width, int height, bool maximized) {
    m_savedWindowMaximized = maximized;
    QSettings s(localSettingsOrg(), localSettingsApp());
    s.setValue(QStringLiteral("window/maximized"), maximized);
    if (!maximized && width >= 920 && height >= 600) {
        m_savedWindowX = x;
        m_savedWindowY = y;
        m_savedWindowWidth = width;
        m_savedWindowHeight = height;
        s.setValue(QStringLiteral("window/x"), x);
        s.setValue(QStringLiteral("window/y"), y);
        s.setValue(QStringLiteral("window/width"), width);
        s.setValue(QStringLiteral("window/height"), height);
    }
}

void LibraryStore::loadLibrary() {
    QString err;
    m_artworks = m_storage.loadArtworks(&err);
    if (!err.isEmpty()) {
        setLastErrorMessage(QStringLiteral("ライブラリの読み込みに失敗しました: %1").arg(err));
    }
    loadTrashAndPurgeExpired();
    rebuildMetadataCache();
    refreshFilteredResults();
    syncSelectedPagesModel();
    emit libraryChanged();
    scheduleMissingVisualAnalysis();
}

void LibraryStore::saveLibrary(bool triggerAutoSync) {
    QString err;
    if (!m_storage.saveArtworks(m_artworks, &err)) {
        setLastErrorMessage(QStringLiteral("ライブラリの保存に失敗しました: %1").arg(err));
    }
    rebuildMetadataCache();
    refreshFilteredResults();
    syncSelectedPagesModel();
    emit libraryChanged();
    emit selectedArtworkChanged();
    if (triggerAutoSync) {
        scheduleAutoSyncIfNeeded();
    }
}

void LibraryStore::loadTrashAndPurgeExpired() {
    m_trashedArtworks = m_storage.loadTrashedArtworks();
    const QDateTime now = QDateTime::currentDateTimeUtc();
    bool removedAny = false;
    for (int i = static_cast<int>(m_trashedArtworks.size()) - 1; i >= 0; --i) {
        const auto& item = m_trashedArtworks.at(i);
        if (item.deletedAt.daysTo(now) >= TrashRetentionDays) {
            m_storage.removeTrashedArtworkDirectory(item.artwork.id);
            m_trashedArtworks.removeAt(i);
            removedAny = true;
        }
    }
    // Also clean up old staged deleted pages (> 30 days) or leftover staging files on startup
    const QString pageStaging = QDir(m_storage.trashDirectoryPath()).filePath(QStringLiteral("_pages"));
    if (QDir(pageStaging).exists()) {
        QDirIterator it(pageStaging, QDir::Files);
        while (it.hasNext()) {
            const QString filePath = it.next();
            const QFileInfo fi(filePath);
            if (fi.lastModified().toUTC().daysTo(now) >= TrashRetentionDays || m_undoStack.isEmpty()) {
                QFile::remove(filePath);
            }
        }
    }
    if (removedAny) {
        m_storage.saveTrashedArtworks(m_trashedArtworks);
    }
    emit trashChanged();
}

void LibraryStore::saveTrash() {
    m_storage.saveTrashedArtworks(m_trashedArtworks);
    emit trashChanged();
}

QVariantList LibraryStore::trashedArtworksVariant() const {
    const QDateTime now = QDateTime::currentDateTimeUtc();
    QVariantList list;
    list.reserve(m_trashedArtworks.size());
    for (const TrashedArtwork& item : m_trashedArtworks) {
        const Artwork& art = item.artwork;
        QString coverUrl;
        if (const ArtworkPage* cover = art.coverPage()) {
            QString rel = cover->relativePath;
            rel.replace(QLatin1Char('\\'), QLatin1Char('/'));
            // Artworks/<ID>/<file> -> Trash/<ID>/<file>
            if (rel.startsWith(QStringLiteral("Artworks/"))) {
                rel = QStringLiteral("Trash/") + rel.mid(9);
            }
            const QString absPath = QDir(m_storage.rootDir()).filePath(rel);
            if (QFileInfo::exists(absPath)) {
                const QString encoded = QString::fromUtf8(QUrl::toPercentEncoding(absPath));
                coverUrl = QStringLiteral("image://folio/thumb/520/%1").arg(encoded);
            }
        }
        const int elapsedDays = static_cast<int>(qMax<qint64>(0, item.deletedAt.daysTo(now)));
        const int remainingDays = qMax(0, TrashRetentionDays - elapsedDays);
        list.append(QVariantMap{
            {QStringLiteral("id"), art.id},
            {QStringLiteral("title"), art.displayTitle()},
            {QStringLiteral("artist"), art.displayArtist()},
            {QStringLiteral("pageCount"), art.pageCount()},
            {QStringLiteral("coverImageUrl"), coverUrl},
            {QStringLiteral("deletedAtText"), item.deletedAt.toLocalTime().toString(QStringLiteral("yyyy/MM/dd HH:mm"))},
            {QStringLiteral("remainingDays"), remainingDays}
        });
    }
    return list;
}

void LibraryStore::rebuildMetadataCache() {
    int fav = 0;
    int orig = 0;
    int deriv = 0;
    int multi = 0;
    for (const Artwork& a : m_artworks) {
        if (a.isFavorite) ++fav;
        if (a.workKind == WorkKind::Original) ++orig;
        else ++deriv;
        if (a.pages.size() > 1) ++multi;
    }

    const bool countsDiff = (fav != m_favoritesCount || orig != m_originalCount
                             || deriv != m_derivativeCount || multi != m_multiPageCount);
    m_favoritesCount = fav;
    m_originalCount = orig;
    m_derivativeCount = deriv;
    m_multiPageCount = multi;
    if (countsDiff) {
        emit countsChanged();
    }

    QVector<CountedItem> nextSeries = computeSeriesList();
    if (nextSeries != m_cachedSeries) {
        m_cachedSeries = std::move(nextSeries);
        m_cachedSeriesVariant = toVariantList(m_cachedSeries);
        emit seriesListChanged();
    }

    QVector<CountedItem> nextChars = computeCharactersList();
    if (nextChars != m_cachedCharacters) {
        m_cachedCharacters = std::move(nextChars);
        m_cachedCharactersVariant = toVariantList(m_cachedCharacters);
        emit charactersListChanged();
    }

    QVector<CountedItem> nextArtists = computeArtistsList();
    if (nextArtists != m_cachedArtists) {
        m_cachedArtists = std::move(nextArtists);
        m_cachedArtistsVariant = toVariantList(m_cachedArtists);
        emit artistsListChanged();
    }

    QVector<CountedItem> nextTags = computeTagsList();
    if (nextTags != m_cachedTags) {
        m_cachedTags = std::move(nextTags);
        m_cachedTagsVariant = toVariantList(m_cachedTags);
        emit tagsListChanged();
    }
}

void LibraryStore::syncSelectedPagesModel() {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx < 0) {
        m_selectedPagesModel.clear();
        return;
    }
    const Artwork& art = m_artworks.at(idx);
    m_selectedPagesModel.setPages(art.id, art.pages, m_storage);
}

int LibraryStore::findArtworkIndex(const QString& artworkId) const {
    if (artworkId.isEmpty()) return -1;
    const QString norm = FolioUuid::normalize(artworkId);
    for (int i = 0; i < m_artworks.size(); ++i) {
        if (FolioUuid::normalize(m_artworks.at(i).id) == norm) {
            return i;
        }
    }
    return -1;
}

QVector<CountedItem> LibraryStore::countedStrings(const QVector<QStringList>& groups) const {
    QMap<QString, int> counts;
    for (const QStringList& group : groups) {
        QSet<QString> unique(group.begin(), group.end());
        for (const QString& item : unique) {
            if (!item.isEmpty()) {
                counts[item] = counts.value(item, 0) + 1;
            }
        }
    }
    QVector<CountedItem> out;
    out.reserve(counts.size());
    for (auto it = counts.constBegin(); it != counts.constEnd(); ++it) {
        out.append({it.key(), it.value()});
    }
    std::sort(out.begin(), out.end(), [](const CountedItem& a, const CountedItem& b) {
        if (a.count != b.count) return a.count > b.count;
        return NaturalSort::lessThan(a.name, b.name);
    });
    return out;
}

QVector<CountedItem> LibraryStore::computeSeriesList() const {
    QMap<QString, int> counts;
    for (const Artwork& a : m_artworks) {
        if (a.workKind == WorkKind::Derivative) {
            const QString s = a.sourceSeries.trimmed();
            if (!s.isEmpty()) counts[s] = counts.value(s, 0) + 1;
        }
    }
    QVector<CountedItem> out;
    out.reserve(counts.size());
    for (auto it = counts.constBegin(); it != counts.constEnd(); ++it) out.append({it.key(), it.value()});
    std::sort(out.begin(), out.end(), [](const CountedItem& a, const CountedItem& b) {
        if (a.count != b.count) return a.count > b.count;
        return NaturalSort::lessThan(a.name, b.name);
    });
    return out;
}

QVector<CountedItem> LibraryStore::computeCharactersList() const {
    QVector<QStringList> groups;
    groups.reserve(m_artworks.size());
    for (const auto& a : m_artworks) groups.append(a.characters);
    return countedStrings(groups);
}

QVector<CountedItem> LibraryStore::computeArtistsList() const {
    QMap<QString, int> counts;
    for (const Artwork& a : m_artworks) {
        const QString s = a.artist.trimmed();
        if (!s.isEmpty()) counts[s] = counts.value(s, 0) + 1;
    }
    QVector<CountedItem> out;
    out.reserve(counts.size());
    for (auto it = counts.constBegin(); it != counts.constEnd(); ++it) out.append({it.key(), it.value()});
    std::sort(out.begin(), out.end(), [](const CountedItem& a, const CountedItem& b) {
        if (a.count != b.count) return a.count > b.count;
        return NaturalSort::lessThan(a.name, b.name);
    });
    return out;
}

QVector<CountedItem> LibraryStore::computeTagsList() const {
    QVector<QStringList> groups;
    groups.reserve(m_artworks.size());
    for (const auto& a : m_artworks) groups.append(a.userVisibleTags());
    return countedStrings(groups);
}

QString LibraryStore::selectedFilterType() const {
    switch (m_selectedFilter.type) {
    case SidebarFilterType::All: return QStringLiteral("all");
    case SidebarFilterType::Favorites: return QStringLiteral("favorites");
    case SidebarFilterType::Original: return QStringLiteral("original");
    case SidebarFilterType::Derivative: return QStringLiteral("derivative");
    case SidebarFilterType::MultiPage: return QStringLiteral("multiPage");
    case SidebarFilterType::Tag: return QStringLiteral("tag");
    case SidebarFilterType::Character: return QStringLiteral("character");
    case SidebarFilterType::Artist: return QStringLiteral("artist");
    case SidebarFilterType::Series: return QStringLiteral("series");
    case SidebarFilterType::Trash: return QStringLiteral("trash");
    }
    return QStringLiteral("all");
}

QString LibraryStore::navigationTitle() const {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx >= 0) {
        return m_artworks.at(idx).displayTitle();
    }
    switch (m_selectedFilter.type) {
    case SidebarFilterType::All: return QStringLiteral("すべての作品");
    case SidebarFilterType::Favorites: return QStringLiteral("お気に入り");
    case SidebarFilterType::Original: return QStringLiteral("オリジナル");
    case SidebarFilterType::Derivative: return QStringLiteral("二次創作");
    case SidebarFilterType::MultiPage: return QStringLiteral("複数ページ作品");
    case SidebarFilterType::Tag: return QStringLiteral("タグ: %1").arg(m_selectedFilter.value);
    case SidebarFilterType::Character: return QStringLiteral("キャラクター: %1").arg(m_selectedFilter.value);
    case SidebarFilterType::Artist: return QStringLiteral("作者: %1").arg(m_selectedFilter.value);
    case SidebarFilterType::Series: return QStringLiteral("元作品: %1").arg(m_selectedFilter.value);
    case SidebarFilterType::Trash: return QStringLiteral("ゴミ箱");
    }
    return QStringLiteral("すべての作品");
}

QString LibraryStore::navigationSubtitle() const {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx >= 0) {
        const Artwork& art = m_artworks.at(idx);
        if (art.workKind == WorkKind::Derivative && !art.sourceSeries.trimmed().isEmpty()) {
            return QStringLiteral("%1 / %2").arg(art.displayArtist(), art.sourceSeries);
        }
        return art.displayArtist();
    }
    return {};
}

QString LibraryStore::filterContextKey() const {
    return QStringLiteral("%1|%2|%3|%4|%5")
        .arg(m_selectedFilter.keyString())
        .arg(mediaKindFilterToString(m_selectedMediaKindFilter))
        .arg(m_searchText)
        .arg(sortOrderToString(m_sortOrder))
        .arg(m_similarityAnchorId);
}

void LibraryStore::checkAndEmitFilterContextChanged() {
    const QString key = filterContextKey();
    if (key != m_lastFilterContextKey) {
        m_lastFilterContextKey = key;
        emit filterContextChanged();
    }
}

QString LibraryStore::similarityAnchorTitle() const {
    const int idx = findArtworkIndex(m_similarityAnchorId);
    return idx >= 0 ? m_artworks.at(idx).displayTitle() : QString();
}

void LibraryStore::setSelectedMediaKindFilterStr(const QString& raw) {
    const MediaKindFilter next = mediaKindFilterFromString(raw);
    if (next == m_selectedMediaKindFilter) return;
    performNavigation([&]() {
        m_selectedMediaKindFilter = next;
    });
}

void LibraryStore::setSearchText(const QString& text) {
    if (text == m_searchText) return;
    m_searchText = text;
    emit navigationChanged();
    m_searchDebounceTimer.start();
}

void LibraryStore::setSortOrderStr(const QString& raw) {
    const SortOrder next = sortOrderFromString(raw);
    if (next == m_sortOrder) return;
    m_sortOrder = next;
    saveUiSettings();
    emit navigationChanged();
    refreshFilteredResults();
}

QVariantMap LibraryStore::selectedArtworkMap() const {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx < 0) return {};
    const Artwork& a = m_artworks.at(idx);
    QStringList colorTags;
    QStringList aiLabels;
    bool hasFeatureVec = false;
    if (a.visualAnalysis.has_value()) {
        colorTags = a.visualAnalysis->colorTags;
        aiLabels = a.visualAnalysis->labels.mid(0, 6);
        hasFeatureVec = !a.visualAnalysis->featureVector.isEmpty() || !colorTags.isEmpty();
    }
    return {
        {QStringLiteral("id"), a.id},
        {QStringLiteral("title"), a.title},
        {QStringLiteral("displayTitle"), a.displayTitle()},
        {QStringLiteral("artist"), a.artist},
        {QStringLiteral("displayArtist"), a.displayArtist()},
        {QStringLiteral("workKind"), workKindToJson(a.workKind)},
        {QStringLiteral("workKindDisplay"), workKindDisplayName(a.workKind)},
        {QStringLiteral("mediaKind"), a.mediaKind() == ArtworkMediaKind::Manga ? QStringLiteral("manga") : QStringLiteral("illustration")},
        {QStringLiteral("mediaKindDisplay"), mediaKindDisplayName(a.mediaKind())},
        {QStringLiteral("sourceSeries"), a.sourceSeries},
        {QStringLiteral("characters"), a.characters},
        {QStringLiteral("tags"), a.userVisibleTags()},
        {QStringLiteral("note"), a.note},
        {QStringLiteral("isFavorite"), a.isFavorite},
        {QStringLiteral("pageCount"), a.pageCount()},
        {QStringLiteral("colorTags"), colorTags},
        {QStringLiteral("aiLabels"), aiLabels},
        {QStringLiteral("hasVisualAnalysis"), a.visualAnalysis.has_value()},
        {QStringLiteral("canFindSimilar"), hasFeatureVec}
    };
}

QVariantList LibraryStore::selectedArtworkPagesVariant() const {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx < 0) return {};
    const Artwork& a = m_artworks.at(idx);
    QVariantList list;
    list.reserve(a.pages.size());
    for (int i = 0; i < a.pages.size(); ++i) {
        const ArtworkPage& p = a.pages.at(i);
        const QString absPath = m_storage.filePathForPage(p);
        const QString encoded = QString::fromUtf8(QUrl::toPercentEncoding(absPath));
        list.append(QVariantMap{
            {QStringLiteral("id"), p.id},
            {QStringLiteral("index"), i},
            {QStringLiteral("originalFileName"), p.originalFileName},
            {QStringLiteral("pixelWidth"), p.pixelWidth},
            {QStringLiteral("pixelHeight"), p.pixelHeight},
            {QStringLiteral("fileSizeBytes"), p.fileSizeBytes},
            {QStringLiteral("thumbUrl"), QStringLiteral("image://folio/thumb/180/%1").arg(encoded)},
            {QStringLiteral("fullUrl"), QStringLiteral("image://folio/full/%1").arg(encoded)}
        });
    }
    return list;
}

QVariantList LibraryStore::selectedArtworkLinksVariant() const {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx < 0) return {};
    const Artwork& a = m_artworks.at(idx);
    QVariantList list;
    for (const SourceLink& link : a.sourceLinks) {
        list.append(QVariantMap{
            {QStringLiteral("id"), link.id},
            {QStringLiteral("urlString"), link.urlString},
            {QStringLiteral("label"), link.label},
            {QStringLiteral("platformName"), link.platformName()},
            {QStringLiteral("valid"), link.parsedUrl().isValid()}
        });
    }
    return list;
}

void LibraryStore::setViewerLayoutModeStr(const QString& raw) {
    const ViewerLayoutMode next = viewerLayoutFromString(raw);
    if (next == m_viewerLayoutMode) return;
    m_viewerLayoutMode = next;
    saveUiSettings();
    emit viewerSessionChanged();
}

void LibraryStore::setViewerReadingDirectionStr(const QString& raw) {
    const ReadingDirection next = readingDirectionFromString(raw);
    if (next == m_viewerReadingDirection) return;
    m_viewerReadingDirection = next;
    saveUiSettings();
    emit viewerSessionChanged();
}

void LibraryStore::setCurrentPageIndex(int idx) {
    const int artIdx = findArtworkIndex(m_selectedArtworkId);
    const int maxIdx = artIdx >= 0 ? qMax(0, m_artworks.at(artIdx).pageCount() - 1) : 0;
    const int clamped = qBound(0, idx, maxIdx);
    if (clamped == m_currentPageIndex) return;
    m_currentPageIndex = clamped;
    emit viewerSessionChanged();
}

void LibraryStore::syncCurrentPageFromScroll(int idx) {
    const int artIdx = findArtworkIndex(m_selectedArtworkId);
    const int maxIdx = artIdx >= 0 ? qMax(0, m_artworks.at(artIdx).pageCount() - 1) : 0;
    const int clamped = qBound(0, idx, maxIdx);
    if (clamped == m_currentPageIndex) return;
    m_currentPageIndex = clamped;
    emit viewerSessionChanged();
}

void LibraryStore::setZoomScale(double scale) {
    const double clamped = ViewerGestureHelper::clampZoom(scale);
    if (qFuzzyCompare(clamped, m_zoomScale)) return;
    m_zoomScale = clamped;
    emit viewerSessionChanged();
}

void LibraryStore::setInspectorVisible(bool visible) {
    if (visible == m_inspectorVisible) return;
    m_inspectorVisible = visible;
    saveUiSettings();
    emit viewerSessionChanged();
}

void LibraryStore::setFullScreenPresentation(bool full) {
    if (full == m_fullScreenPresentation) return;
    m_fullScreenPresentation = full;
    emit viewerSessionChanged();
}

void LibraryStore::setThemePreference(const QString& pref) {
    if (pref == m_themePreference) return;
    m_themePreference = pref;
    saveUiSettings();
    emit uiSettingsChanged();
}

void LibraryStore::setThumbnailSize(double sz) {
    const double clamped = qBound(140.0, sz, 320.0);
    if (qFuzzyCompare(clamped, m_thumbnailSize)) return;
    m_thumbnailSize = clamped;
    saveUiSettings();
    emit uiSettingsChanged();
}

void LibraryStore::setSidebarWidth(double w) {
    const double clamped = qBound(200.0, w, 360.0);
    if (qFuzzyCompare(clamped, m_sidebarWidth)) return;
    m_sidebarWidth = clamped;
    saveUiSettings();
    emit uiSettingsChanged();
}

void LibraryStore::setSidebarLibraryExpanded(bool v) { if (v != m_sidebarLibraryExpanded) { m_sidebarLibraryExpanded = v; saveUiSettings(); emit uiSettingsChanged(); } }
void LibraryStore::setSidebarKindExpanded(bool v) { if (v != m_sidebarKindExpanded) { m_sidebarKindExpanded = v; saveUiSettings(); emit uiSettingsChanged(); } }
void LibraryStore::setSidebarSeriesExpanded(bool v) { if (v != m_sidebarSeriesExpanded) { m_sidebarSeriesExpanded = v; saveUiSettings(); emit uiSettingsChanged(); } }
void LibraryStore::setSidebarCharactersExpanded(bool v) { if (v != m_sidebarCharactersExpanded) { m_sidebarCharactersExpanded = v; saveUiSettings(); emit uiSettingsChanged(); } }
void LibraryStore::setSidebarArtistsExpanded(bool v) { if (v != m_sidebarArtistsExpanded) { m_sidebarArtistsExpanded = v; saveUiSettings(); emit uiSettingsChanged(); } }
void LibraryStore::setSidebarTagsExpanded(bool v) { if (v != m_sidebarTagsExpanded) { m_sidebarTagsExpanded = v; saveUiSettings(); emit uiSettingsChanged(); } }

bool LibraryStore::canGoPrevArtwork() const {
    if (m_selectedArtworkId.isEmpty()) return false;
    return m_filteredModel.indexOfArtworkId(m_selectedArtworkId) > 0;
}

bool LibraryStore::canGoNextArtwork() const {
    if (m_selectedArtworkId.isEmpty()) return false;
    const int row = m_filteredModel.indexOfArtworkId(m_selectedArtworkId);
    return row >= 0 && row + 1 < m_filteredModel.rowCount();
}

void LibraryStore::openAdjacentArtwork(int delta) {
    if (delta == 0 || m_selectedArtworkId.isEmpty()) return;
    const int row = m_filteredModel.indexOfArtworkId(m_selectedArtworkId);
    if (row < 0) return;
    const int targetRow = row + delta;
    if (targetRow < 0 || targetRow >= m_filteredModel.rowCount()) return;
    const QString nextId = m_filteredModel.artworkIdAt(targetRow);
    if (!nextId.isEmpty()) {
        openArtwork(nextId);
    }
}

void LibraryStore::openArtwork(const QString& artworkId) {
    const QString norm = FolioUuid::normalize(artworkId);
    if (findArtworkIndex(norm) < 0) return;
    performNavigation([&]() {
        m_selectedArtworkId = norm;
    });
    resetViewerForNewArtwork();
    syncSelectedPagesModel();
    emit selectedArtworkChanged();
}

void LibraryStore::closeArtwork() {
    if (m_selectedArtworkId.isEmpty()) return;
    if (m_fullScreenPresentation) {
        m_fullScreenPresentation = false;
        emit viewerSessionChanged();
    }
    performNavigation([&]() {
        m_selectedArtworkId.clear();
    });
    syncSelectedPagesModel();
    emit selectedArtworkChanged();
}

void LibraryStore::navigateToFilter(const QString& filterType, const QString& value) {
    SidebarFilter next;
    if (filterType == QStringLiteral("favorites")) next.type = SidebarFilterType::Favorites;
    else if (filterType == QStringLiteral("original")) next.type = SidebarFilterType::Original;
    else if (filterType == QStringLiteral("derivative")) next.type = SidebarFilterType::Derivative;
    else if (filterType == QStringLiteral("multiPage")) next.type = SidebarFilterType::MultiPage;
    else if (filterType == QStringLiteral("tag")) { next.type = SidebarFilterType::Tag; next.value = value; }
    else if (filterType == QStringLiteral("character")) { next.type = SidebarFilterType::Character; next.value = value; }
    else if (filterType == QStringLiteral("artist")) { next.type = SidebarFilterType::Artist; next.value = value; }
    else if (filterType == QStringLiteral("series")) { next.type = SidebarFilterType::Series; next.value = value; }
    else if (filterType == QStringLiteral("trash")) next.type = SidebarFilterType::Trash;
    else next.type = SidebarFilterType::All;

    if (m_fullScreenPresentation) {
        m_fullScreenPresentation = false;
        emit viewerSessionChanged();
    }
    performNavigation([&]() {
        m_similarityAnchorId.clear();
        m_selectedArtworkId.clear();
        m_selectedFilter = next;
    });
    syncSelectedPagesModel();
    emit selectedArtworkChanged();
}

void LibraryStore::findSimilarArtworks(const QString& artworkId) {
    const QString norm = FolioUuid::normalize(artworkId);
    if (findArtworkIndex(norm) < 0) return;
    if (m_fullScreenPresentation) {
        m_fullScreenPresentation = false;
        emit viewerSessionChanged();
    }
    performNavigation([&]() {
        m_similarityAnchorId = norm;
        m_selectedArtworkId.clear();
    });
    syncSelectedPagesModel();
    emit selectedArtworkChanged();
}

void LibraryStore::clearSimilaritySearch() {
    if (m_similarityAnchorId.isEmpty()) return;
    performNavigation([&]() {
        m_similarityAnchorId.clear();
    });
}

void LibraryStore::goBack() {
    while (!m_backStack.isEmpty()) {
        const NavigationSnapshot prev = m_backStack.takeLast();
        if (!isSnapshotValid(prev)) continue;
        m_forwardStack.append(currentSnapshot());
        applySnapshot(prev);
        return;
    }
    emit navigationChanged();
}

void LibraryStore::goForward() {
    while (!m_forwardStack.isEmpty()) {
        const NavigationSnapshot next = m_forwardStack.takeLast();
        if (!isSnapshotValid(next)) continue;
        m_backStack.append(currentSnapshot());
        applySnapshot(next);
        return;
    }
    emit navigationChanged();
}

NavigationSnapshot LibraryStore::currentSnapshot() const {
    return {
        m_selectedFilter,
        m_selectedMediaKindFilter,
        m_selectedArtworkId,
        m_similarityAnchorId,
        m_searchText
    };
}

void LibraryStore::performNavigation(const std::function<void()>& mutate) {
    const NavigationSnapshot before = currentSnapshot();
    mutate();
    const NavigationSnapshot after = currentSnapshot();
    if (before == after) return;

    if (m_backStack.isEmpty() || m_backStack.last() != before) {
        m_backStack.append(before);
        if (m_backStack.size() > 50) {
            m_backStack.remove(0, m_backStack.size() - 50);
        }
    }
    m_forwardStack.clear();

    const bool filterChanged =
        (before.selectedFilter != after.selectedFilter)
        || (before.selectedMediaKindFilter != after.selectedMediaKindFilter)
        || (before.similarityAnchorId != after.similarityAnchorId)
        || (before.searchText != after.searchText);

    emit navigationChanged();
    if (filterChanged) {
        refreshFilteredResults();
    }
}

void LibraryStore::applySnapshot(const NavigationSnapshot& snap) {
    const NavigationSnapshot before = currentSnapshot();
    const bool artworkChanged = (m_selectedArtworkId != snap.selectedArtworkId);
    m_selectedFilter = snap.selectedFilter;
    m_selectedMediaKindFilter = snap.selectedMediaKindFilter;
    m_selectedArtworkId = snap.selectedArtworkId;
    m_similarityAnchorId = snap.similarityAnchorId;
    m_searchText = snap.searchText;

    if (m_selectedArtworkId.isEmpty() && m_fullScreenPresentation) {
        m_fullScreenPresentation = false;
        emit viewerSessionChanged();
    } else if (artworkChanged) {
        resetViewerForNewArtwork();
    }

    const bool filterChanged =
        (before.selectedFilter != snap.selectedFilter)
        || (before.selectedMediaKindFilter != snap.selectedMediaKindFilter)
        || (before.similarityAnchorId != snap.similarityAnchorId)
        || (before.searchText != snap.searchText);

    syncSelectedPagesModel();
    emit navigationChanged();
    emit selectedArtworkChanged();
    if (filterChanged) {
        refreshFilteredResults();
    }
}

bool LibraryStore::isSnapshotValid(const NavigationSnapshot& snap) const {
    if (!snap.selectedArtworkId.isEmpty() && findArtworkIndex(snap.selectedArtworkId) < 0) return false;
    if (!snap.similarityAnchorId.isEmpty() && findArtworkIndex(snap.similarityAnchorId) < 0) return false;
    return true;
}

void LibraryStore::resetViewerForNewArtwork() {
    m_currentPageIndex = 0;
    m_zoomScale = 1.0;
    emit viewerSessionChanged();
}

void LibraryStore::jumpToPage(int index) {
    const int artIdx = findArtworkIndex(m_selectedArtworkId);
    if (artIdx < 0) return;
    const int count = m_artworks.at(artIdx).pageCount();
    if (count <= 0) return;
    m_currentPageIndex = qBound(0, index, count - 1);
    if (m_viewerLayoutMode != ViewerLayoutMode::VerticalScroll) {
        m_zoomScale = 1.0;
    }
    emit viewerSessionChanged();
}

void LibraryStore::zoomIn() { setZoomScale(m_zoomScale + 0.25); }
void LibraryStore::zoomOut() { setZoomScale(m_zoomScale - 0.25); }
void LibraryStore::resetZoom() { setZoomScale(1.0); }
void LibraryStore::toggleDoubleClickZoom() { setZoomScale(m_zoomScale > 1.15 ? 1.0 : 2.0); }

double LibraryStore::computeWheelZoomScale(double currentScale, double deltaY) const {
    return ViewerGestureHelper::computeWheelZoomScale(currentScale, deltaY);
}

int LibraryStore::computeSwipePageTurnDirection(double dx, double dy, double zoom) const {
    return ViewerGestureHelper::computeSwipePageTurnDirection(dx, dy, zoom);
}

double LibraryStore::savedGridOffset(const QString& contextKey) const {
    return m_savedGridOffsets.value(contextKey, 0.0);
}

void LibraryStore::saveGridOffset(const QString& contextKey, double offset) {
    if (m_selectedArtworkId.isEmpty()) {
        m_savedGridOffsets.insert(contextKey, qMax(0.0, offset));
    }
}

void LibraryStore::refreshFilteredResults() {
    checkAndEmitFilterContextChanged();

    if (m_selectedFilter.type == SidebarFilterType::Trash) {
        m_filteredModel.setItems({}, m_storage.rootDir());
        emit filteredChanged();
        return;
    }

    auto matchesMediaKind = [this](const Artwork& art) -> bool {
        switch (m_selectedMediaKindFilter) {
        case MediaKindFilter::All: return true;
        case MediaKindFilter::Illustration: return art.mediaKind() == ArtworkMediaKind::Illustration;
        case MediaKindFilter::Manga: return art.mediaKind() == ArtworkMediaKind::Manga;
        }
        return true;
    };

    const int anchorIdx = findArtworkIndex(m_similarityAnchorId);
    if (anchorIdx >= 0) {
        const Artwork& anchor = m_artworks.at(anchorIdx);
        QVector<ArtworkSearchResult> similar = m_searchEngine.findVisuallySimilar(anchor, m_artworks);
        QVector<ArtworkSearchResult> kindFiltered;
        for (const auto& r : similar) {
            if (matchesMediaKind(r.artwork)) kindFiltered.append(r);
        }
        const QString trimmed = m_searchText.trimmed();
        if (!trimmed.isEmpty()) {
            QVector<Artwork> sub;
            sub.reserve(kindFiltered.size());
            for (const auto& r : kindFiltered) sub.append(r.artwork);
            const auto hits = m_searchEngine.unifiedSearchWithAnalyzer(trimmed, sub, &m_visualAnalyzer);
            QSet<QString> hitIds;
            for (const auto& h : hits) hitIds.insert(h.artwork.id);
            QVector<ArtworkSearchResult> narrowed;
            for (const auto& r : kindFiltered) {
                if (hitIds.contains(r.artwork.id)) narrowed.append(r);
            }
            kindFiltered = narrowed;
        }
        m_filteredModel.setItems(kindFiltered, m_storage.rootDir());
        emit filteredChanged();
        return;
    }

    QVector<Artwork> base;
    base.reserve(m_artworks.size());
    for (const Artwork& art : m_artworks) {
        if (!matchesMediaKind(art)) continue;
        bool ok = false;
        switch (m_selectedFilter.type) {
        case SidebarFilterType::All: ok = true; break;
        case SidebarFilterType::Favorites: ok = art.isFavorite; break;
        case SidebarFilterType::Original: ok = (art.workKind == WorkKind::Original); break;
        case SidebarFilterType::Derivative: ok = (art.workKind == WorkKind::Derivative); break;
        case SidebarFilterType::MultiPage: ok = (art.pages.size() > 1); break;
        case SidebarFilterType::Tag: ok = art.tags.contains(m_selectedFilter.value); break;
        case SidebarFilterType::Character: ok = art.characters.contains(m_selectedFilter.value); break;
        case SidebarFilterType::Artist: ok = (art.artist == m_selectedFilter.value); break;
        case SidebarFilterType::Series: ok = (art.workKind == WorkKind::Derivative && art.sourceSeries == m_selectedFilter.value); break;
        case SidebarFilterType::Trash: ok = false; break;
        }
        if (ok) base.append(art);
    }

    const QString trimmedQuery = m_searchText.trimmed();
    if (!trimmedQuery.isEmpty()) {
        const auto results = m_searchEngine.unifiedSearchWithAnalyzer(trimmedQuery, base, &m_visualAnalyzer);
        m_filteredModel.setItems(results, m_storage.rootDir());
        emit filteredChanged();
        return;
    }

    std::sort(base.begin(), base.end(), [this](const Artwork& a, const Artwork& b) {
        switch (m_sortOrder) {
        case SortOrder::Newest: return a.createdAt > b.createdAt;
        case SortOrder::Oldest: return a.createdAt < b.createdAt;
        case SortOrder::TitleAscending: return NaturalSort::lessThan(a.displayTitle(), b.displayTitle());
        case SortOrder::ArtistAscending: return NaturalSort::lessThan(a.displayArtist(), b.displayArtist());
        }
        return a.createdAt > b.createdAt;
    });

    QVector<ArtworkSearchResult> results;
    results.reserve(base.size());
    for (const Artwork& a : base) {
        results.append({a, 1.0, {}});
    }
    m_filteredModel.setItems(results, m_storage.rootDir());
    emit filteredChanged();
}

QStringList LibraryStore::normalizeStringList(const QStringList& items) {
    QSet<QString> seen;
    QStringList out;
    for (const QString& raw : items) {
        const QString trimmed = raw.trimmed();
        if (!trimmed.isEmpty() && !seen.contains(trimmed)) {
            seen.insert(trimmed);
            out.append(trimmed);
        }
    }
    return out;
}

void LibraryStore::pushUndo(UndoEntry entry) {
    if (m_isUndoing) return;
    m_undoStack.append(std::move(entry));
    if (m_undoStack.size() > MaxUndoEntries) {
        const UndoEntry dropped = m_undoStack.takeFirst();
        if (dropped.kind == UndoEntry::Kind::RestoreRemovedPage && !dropped.stagedPagePath.isEmpty()) {
            QFile::remove(dropped.stagedPagePath);
        }
    }
    emit undoStateChanged();
}

void LibraryStore::clearUndoStack() {
    for (const auto& e : m_undoStack) {
        if (e.kind == UndoEntry::Kind::RestoreRemovedPage && !e.stagedPagePath.isEmpty()) {
            QFile::remove(e.stagedPagePath);
        }
    }
    m_undoStack.clear();
    emit undoStateChanged();
}

void LibraryStore::notifyToast(const QString& message, bool canUndoAction) {
    if (!message.trimmed().isEmpty()) {
        emit toastRequested(message, canUndoAction && canUndo());
    }
}

QString LibraryStore::createArtworkInternal(
    const QStringList& imagePaths,
    const QString& title,
    const QString& artist,
    WorkKind workKind,
    ArtworkMediaKind mediaKind,
    const QString& sourceSeries,
    const QStringList& characters,
    const QStringList& tags,
    const QVector<SourceLink>& sourceLinks,
    const QString& note) {
    const QString artworkId = FolioUuid::create();
    QVector<ArtworkPage> pages;
    for (const QString& path : imagePaths) {
        if (!LibraryStorage::isSupportedImagePath(path)) continue;
        QString err;
        if (auto page = m_storage.importImageFile(path, artworkId, &err)) {
            pages.append(*page);
        }
    }
    if (pages.isEmpty()) {
        return {};
    }

    const QString cleanedTitle = title.trimmed();
    const QString fallbackTitle = imagePaths.isEmpty()
        ? QStringLiteral("無題")
        : QFileInfo(imagePaths.first()).completeBaseName();

    const QDateTime now = QDateTime::currentDateTimeUtc();
    Artwork art;
    art.id = artworkId;
    art.title = cleanedTitle.isEmpty() ? fallbackTitle : cleanedTitle;
    art.artist = artist.trimmed();
    art.workKind = workKind;
    art.sourceSeries = (workKind == WorkKind::Derivative) ? sourceSeries.trimmed() : QString();
    art.characters = normalizeStringList(characters);

    QStringList cleanTags;
    for (const QString& t : tags) {
        if (!Artwork::isReservedMediaTag(t)) cleanTags.append(t);
    }
    art.tags = normalizeStringList(cleanTags);
    art.setMediaKind(mediaKind);

    for (const auto& l : sourceLinks) {
        if (!l.urlString.trimmed().isEmpty()) {
            art.sourceLinks.append(l);
        }
    }
    art.pages = pages;
    art.note = note.trimmed();
    art.isFavorite = false;
    art.createdAt = now;
    art.updatedAt = now;

    m_artworks.prepend(art);
    saveLibrary();
    indexArtworkInBackground(artworkId);
    return artworkId;
}

bool LibraryStore::commitPendingImport(
    bool importAsSingle,
    const QString& title,
    const QString& artist,
    const QString& workKindStr,
    const QString& mediaKindStr,
    const QString& sourceSeries,
    const QStringList& characters,
    const QStringList& tags,
    const QString& sourceUrl,
    const QString& sourceLabel,
    const QString& note) {
    if (m_pendingImportPaths.isEmpty()) return false;

    const WorkKind wKind = workKindFromJson(workKindStr);
    const ArtworkMediaKind mKind = (mediaKindStr == QStringLiteral("manga"))
        ? ArtworkMediaKind::Manga
        : ArtworkMediaKind::Illustration;

    QVector<SourceLink> links;
    const QString cleanedUrl = sourceUrl.trimmed();
    if (!cleanedUrl.isEmpty()) {
        links.append(SourceLink{FolioUuid::create(), cleanedUrl, sourceLabel.trimmed()});
    }

    if (importAsSingle || m_pendingImportPaths.size() <= 1) {
        const QString createdId = createArtworkInternal(
            m_pendingImportPaths,
            title,
            artist,
            wKind,
            mKind,
            sourceSeries,
            characters,
            tags,
            links,
            note);
        clearPendingImport();
        if (!createdId.isEmpty()) {
            openArtwork(createdId);
            emit toastRequested(QStringLiteral("作品を追加しました"), false);
            return true;
        }
        return false;
    } else {
        int createdCount = 0;
        for (const QString& p : m_pendingImportPaths) {
            const QString itemTitle = QFileInfo(p).completeBaseName();
            const QString id = createArtworkInternal(
                {p},
                itemTitle,
                artist,
                wKind,
                mKind,
                sourceSeries,
                characters,
                tags,
                links,
                QString());
            if (!id.isEmpty()) ++createdCount;
        }
        clearPendingImport();
        if (createdCount > 0) {
            emit toastRequested(QStringLiteral("%1 件の作品を追加しました").arg(createdCount), false);
            return true;
        }
        return false;
    }
}

void LibraryStore::updateSelectedTitle(const QString& title) {
    updateArtworkTitle(m_selectedArtworkId, title);
}

void LibraryStore::updateArtworkTitle(const QString& artworkId, const QString& title) {
    const int idx = findArtworkIndex(artworkId);
    if (idx < 0 || m_artworks[idx].title == title) return;
    pushUndo(UndoEntry{UndoEntry::Kind::MetadataSnapshot, QStringLiteral("タイトルを変更"), m_artworks[idx].id, m_artworks[idx], m_currentPageIndex});
    m_artworks[idx].title = title;
    m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
    saveLibrary();
    emit navigationChanged();
}

void LibraryStore::updateSelectedArtist(const QString& artist) {
    updateArtworkArtist(m_selectedArtworkId, artist);
}

void LibraryStore::updateArtworkArtist(const QString& artworkId, const QString& artist) {
    const int idx = findArtworkIndex(artworkId);
    if (idx < 0 || m_artworks[idx].artist == artist) return;
    pushUndo(UndoEntry{UndoEntry::Kind::MetadataSnapshot, QStringLiteral("作者を変更"), m_artworks[idx].id, m_artworks[idx], m_currentPageIndex});
    m_artworks[idx].artist = artist;
    m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
    saveLibrary();
    emit navigationChanged();
}

void LibraryStore::updateSelectedMediaKind(const QString& mediaKind) {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx < 0) return;
    const ArtworkMediaKind kind = (mediaKind == QStringLiteral("manga"))
        ? ArtworkMediaKind::Manga
        : ArtworkMediaKind::Illustration;
    if (m_artworks[idx].mediaKind() == kind) return;
    pushUndo(UndoEntry{UndoEntry::Kind::MetadataSnapshot, QStringLiteral("種別を変更"), m_artworks[idx].id, m_artworks[idx], m_currentPageIndex});
    m_artworks[idx].setMediaKind(kind);
    m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
    saveLibrary();
}

void LibraryStore::updateSelectedWorkKind(const QString& workKind) {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx < 0) return;
    const WorkKind kind = workKindFromJson(workKind);
    if (m_artworks[idx].workKind == kind) return;
    pushUndo(UndoEntry{UndoEntry::Kind::MetadataSnapshot, QStringLiteral("区分を変更"), m_artworks[idx].id, m_artworks[idx], m_currentPageIndex});
    m_artworks[idx].workKind = kind;
    if (kind == WorkKind::Original) {
        m_artworks[idx].sourceSeries.clear();
    }
    m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
    saveLibrary();
    emit navigationChanged();
}

void LibraryStore::updateSelectedSourceSeries(const QString& series) {
    updateArtworkSourceSeries(m_selectedArtworkId, series);
}

void LibraryStore::updateArtworkSourceSeries(const QString& artworkId, const QString& series) {
    const int idx = findArtworkIndex(artworkId);
    if (idx < 0 || m_artworks[idx].sourceSeries == series) return;
    pushUndo(UndoEntry{UndoEntry::Kind::MetadataSnapshot, QStringLiteral("元作品を変更"), m_artworks[idx].id, m_artworks[idx], m_currentPageIndex});
    m_artworks[idx].sourceSeries = series;
    m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
    saveLibrary();
    emit navigationChanged();
}

void LibraryStore::updateSelectedNote(const QString& note) {
    updateArtworkNote(m_selectedArtworkId, note);
}

void LibraryStore::updateArtworkNote(const QString& artworkId, const QString& note) {
    const int idx = findArtworkIndex(artworkId);
    if (idx < 0 || m_artworks[idx].note == note) return;
    pushUndo(UndoEntry{UndoEntry::Kind::MetadataSnapshot, QStringLiteral("メモを変更"), m_artworks[idx].id, m_artworks[idx], m_currentPageIndex});
    m_artworks[idx].note = note;
    m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
    saveLibrary();
}

void LibraryStore::toggleFavorite(const QString& artworkId) {
    const int idx = findArtworkIndex(artworkId);
    if (idx < 0) return;
    const bool nextFav = !m_artworks[idx].isFavorite;
    pushUndo(UndoEntry{
        UndoEntry::Kind::MetadataSnapshot,
        nextFav ? QStringLiteral("お気に入りに追加") : QStringLiteral("お気に入りから解除"),
        m_artworks[idx].id,
        m_artworks[idx],
        m_currentPageIndex
    });
    m_artworks[idx].isFavorite = nextFav;
    m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
    saveLibrary();
    emit toastRequested(
        nextFav ? QStringLiteral("お気に入りに追加しました") : QStringLiteral("お気に入りから解除しました"),
        true);
}

void LibraryStore::addTagToSelected(const QString& tag) {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    const QString cleaned = tag.trimmed();
    if (idx < 0 || cleaned.isEmpty()) return;
    if (cleaned == QStringLiteral("漫画")) {
        updateSelectedMediaKind(QStringLiteral("manga"));
        return;
    }
    if (cleaned == QStringLiteral("イラスト")) {
        updateSelectedMediaKind(QStringLiteral("illustration"));
        return;
    }
    if (!m_artworks[idx].tags.contains(cleaned)) {
        pushUndo(UndoEntry{UndoEntry::Kind::MetadataSnapshot, QStringLiteral("タグを追加"), m_artworks[idx].id, m_artworks[idx], m_currentPageIndex});
        m_artworks[idx].tags.append(cleaned);
        m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
        saveLibrary();
    }
}

void LibraryStore::removeTagFromSelected(const QString& tag) {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx < 0) return;
    if (m_artworks[idx].tags.contains(tag)) {
        pushUndo(UndoEntry{UndoEntry::Kind::MetadataSnapshot, QStringLiteral("タグを削除"), m_artworks[idx].id, m_artworks[idx], m_currentPageIndex});
        m_artworks[idx].tags.removeAll(tag);
        m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
        saveLibrary();
    }
}

void LibraryStore::addCharacterToSelected(const QString& character) {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    const QString cleaned = character.trimmed();
    if (idx < 0 || cleaned.isEmpty()) return;
    if (!m_artworks[idx].characters.contains(cleaned)) {
        pushUndo(UndoEntry{UndoEntry::Kind::MetadataSnapshot, QStringLiteral("キャラクターを追加"), m_artworks[idx].id, m_artworks[idx], m_currentPageIndex});
        m_artworks[idx].characters.append(cleaned);
        m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
        saveLibrary();
    }
}

void LibraryStore::removeCharacterFromSelected(const QString& character) {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx < 0) return;
    if (m_artworks[idx].characters.contains(character)) {
        pushUndo(UndoEntry{UndoEntry::Kind::MetadataSnapshot, QStringLiteral("キャラクターを削除"), m_artworks[idx].id, m_artworks[idx], m_currentPageIndex});
        m_artworks[idx].characters.removeAll(character);
        m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
        saveLibrary();
    }
}

void LibraryStore::addSourceLinkToSelected(const QString& url, const QString& label) {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    const QString cleaned = url.trimmed();
    if (idx < 0 || cleaned.isEmpty()) return;
    pushUndo(UndoEntry{UndoEntry::Kind::MetadataSnapshot, QStringLiteral("リンクを追加"), m_artworks[idx].id, m_artworks[idx], m_currentPageIndex});
    m_artworks[idx].sourceLinks.append(SourceLink{FolioUuid::create(), cleaned, label.trimmed()});
    m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
    saveLibrary();
}

void LibraryStore::removeSourceLinkFromSelected(const QString& linkId) {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx < 0) return;
    const auto& links = m_artworks[idx].sourceLinks;
    const bool exists = std::any_of(links.begin(), links.end(), [&linkId](const SourceLink& l) { return l.id == linkId; });
    if (!exists) return;

    pushUndo(UndoEntry{UndoEntry::Kind::MetadataSnapshot, QStringLiteral("リンクを削除"), m_artworks[idx].id, m_artworks[idx], m_currentPageIndex});
    auto& mutableLinks = m_artworks[idx].sourceLinks;
    mutableLinks.erase(std::remove_if(mutableLinks.begin(), mutableLinks.end(), [&linkId](const SourceLink& l) {
        return l.id == linkId;
    }), mutableLinks.end());
    m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
    saveLibrary();
}

void LibraryStore::appendPagesFromUrls(const QList<QUrl>& urls, const QString& artworkId) {
    const int idx = findArtworkIndex(artworkId);
    if (idx < 0) return;
    const QStringList paths = LibraryStorage::expandImagePaths(urls);
    if (paths.isEmpty()) {
        emit toastRequested(QStringLiteral("対応している画像ファイルがありません"), false);
        return;
    }

    const bool wasEmpty = m_artworks[idx].pages.isEmpty();
    int added = 0;
    for (const QString& p : paths) {
        if (auto page = m_storage.importImageFile(p, m_artworks[idx].id)) {
            m_artworks[idx].pages.append(*page);
            ++added;
        }
    }
    if (added == 0) return;
    m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
    saveLibrary();
    emit toastRequested(QStringLiteral("%1 ページを追加しました").arg(added), false);
    if (wasEmpty || !m_artworks[idx].visualAnalysis.has_value()) {
        indexArtworkInBackground(m_artworks[idx].id);
    }
}

void LibraryStore::moveSelectedPage(int fromIndex, int toIndex) {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx < 0) return;
    auto& pages = m_artworks[idx].pages;
    if (fromIndex < 0 || fromIndex >= pages.size()
        || toIndex < 0 || toIndex >= pages.size()
        || fromIndex == toIndex) {
        return;
    }
    pushUndo(UndoEntry{UndoEntry::Kind::MetadataSnapshot, QStringLiteral("ページ順序を変更"), m_artworks[idx].id, m_artworks[idx], m_currentPageIndex});
    pages.move(fromIndex, toIndex);
    m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
    if (m_currentPageIndex == fromIndex) {
        m_currentPageIndex = toIndex;
        emit viewerSessionChanged();
    } else if (fromIndex < m_currentPageIndex && toIndex >= m_currentPageIndex) {
        --m_currentPageIndex;
        emit viewerSessionChanged();
    } else if (fromIndex > m_currentPageIndex && toIndex <= m_currentPageIndex) {
        ++m_currentPageIndex;
        emit viewerSessionChanged();
    }
    saveLibrary();
    if (fromIndex == 0 || toIndex == 0) {
        indexArtworkInBackground(m_artworks[idx].id);
    }
}

void LibraryStore::setSelectedCoverPage(const QString& pageId) {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx < 0) return;
    const auto& pages = m_artworks[idx].pages;
    for (int i = 0; i < pages.size(); ++i) {
        if (pages.at(i).id == pageId) {
            if (i != 0) moveSelectedPage(i, 0);
            return;
        }
    }
}

void LibraryStore::removeSelectedPage(const QString& pageId) {
    const int idx = findArtworkIndex(m_selectedArtworkId);
    if (idx < 0 || m_artworks[idx].pages.size() <= 1) return;
    auto& pages = m_artworks[idx].pages;
    for (int i = 0; i < pages.size(); ++i) {
        if (pages.at(i).id == pageId) {
            UndoEntry undo;
            undo.kind = UndoEntry::Kind::RestoreRemovedPage;
            undo.description = QStringLiteral("ページを削除");
            undo.artworkId = m_artworks[idx].id;
            undo.previousArtwork = m_artworks[idx];
            undo.previousPageIndex = m_currentPageIndex;
            undo.removedPage = pages.at(i);
            undo.removedPageIndex = i;
            undo.stagedPagePath = m_storage.movePageFileToTrashStaging(undo.removedPage);
            pushUndo(std::move(undo));

            pages.removeAt(i);
            m_artworks[idx].updatedAt = QDateTime::currentDateTimeUtc();
            if (m_currentPageIndex >= pages.size()) {
                m_currentPageIndex = qMax(0, static_cast<int>(pages.size()) - 1);
                emit viewerSessionChanged();
            }
            saveLibrary();
            emit toastRequested(QStringLiteral("ページを削除しました"), true);
            if (i == 0) {
                indexArtworkInBackground(m_artworks[idx].id);
            }
            return;
        }
    }
}

void LibraryStore::deleteArtwork(const QString& artworkId) {
    const int idx = findArtworkIndex(artworkId);
    if (idx < 0) return;
    const Artwork art = m_artworks.at(idx);
    const QString normId = FolioUuid::normalize(art.id);

    // Move files to Trash (30-day retention) instead of immediate permanent deletion
    if (!m_storage.moveArtworkToTrashDir(normId)) {
        m_storage.removeArtworkDirectory(normId);
    }
    m_storage.removeVisualAnalysis(normId);

    TrashedArtwork trashed{art, QDateTime::currentDateTimeUtc()};
    m_trashedArtworks.prepend(trashed);
    saveTrash();

    UndoEntry undo;
    undo.kind = UndoEntry::Kind::RestoreArtworkFromTrash;
    undo.description = QStringLiteral("「%1」を削除").arg(art.displayTitle());
    undo.artworkId = normId;
    undo.previousListIndex = idx;
    pushUndo(std::move(undo));

    m_artworks.removeAt(idx);

    if (m_syncState.recordFor(normId).has_value()) {
        m_syncState.markPendingDeletion(normId, QDateTime::currentDateTimeUtc());
        m_storage.saveSyncState(m_syncState);
    }

    if (FolioUuid::normalize(m_selectedArtworkId) == normId) {
        m_selectedArtworkId.clear();
        m_fullScreenPresentation = false;
        emit viewerSessionChanged();
    }
    if (FolioUuid::normalize(m_similarityAnchorId) == normId) {
        m_similarityAnchorId.clear();
    }

    auto prune = [&normId](QVector<NavigationSnapshot>& stack) {
        stack.erase(std::remove_if(stack.begin(), stack.end(), [&normId](const NavigationSnapshot& s) {
            return FolioUuid::normalize(s.selectedArtworkId) == normId
                || FolioUuid::normalize(s.similarityAnchorId) == normId;
        }), stack.end());
    };
    prune(m_backStack);
    prune(m_forwardStack);

    emit navigationChanged();
    saveLibrary();
    emit toastRequested(QStringLiteral("「%1」をゴミ箱に移動しました").arg(art.displayTitle()), true);
}

void LibraryStore::batchSetFavorite(const QStringList& artworkIds, bool favorite) {
    if (artworkIds.isEmpty()) return;
    UndoEntry undo;
    undo.kind = UndoEntry::Kind::BatchAction;
    undo.description = favorite ? QStringLiteral("まとめてお気に入り追加") : QStringLiteral("まとめてお気に入り解除");

    const QDateTime now = QDateTime::currentDateTimeUtc();
    int changed = 0;
    for (const QString& rawId : artworkIds) {
        const int idx = findArtworkIndex(rawId);
        if (idx >= 0 && m_artworks[idx].isFavorite != favorite) {
            undo.batchSnapshots.append({idx, m_artworks[idx]});
            m_artworks[idx].isFavorite = favorite;
            m_artworks[idx].updatedAt = now;
            ++changed;
        }
    }
    if (changed == 0) return;
    pushUndo(std::move(undo));
    saveLibrary();
    emit toastRequested(
        favorite ? QStringLiteral("%1 件をお気に入りに追加しました").arg(changed)
                 : QStringLiteral("%1 件をお気に入りから解除しました").arg(changed),
        true);
}

void LibraryStore::batchEditMetadata(
    const QStringList& artworkIds,
    const QString& artist, bool applyArtist,
    const QString& workKind, bool applyWorkKind,
    const QString& mediaKind, bool applyMediaKind,
    const QString& sourceSeries, bool applySeries,
    const QStringList& addTags,
    const QStringList& addCharacters) {
    if (artworkIds.isEmpty()) return;
    UndoEntry undo;
    undo.kind = UndoEntry::Kind::BatchAction;
    undo.description = QStringLiteral("一括編集");

    const QStringList cleanAddTags = normalizeStringList(addTags);
    const QStringList cleanAddChars = normalizeStringList(addCharacters);
    const QDateTime now = QDateTime::currentDateTimeUtc();
    int changed = 0;

    for (const QString& rawId : artworkIds) {
        const int idx = findArtworkIndex(rawId);
        if (idx < 0) continue;
        const Artwork before = m_artworks[idx];
        Artwork& art = m_artworks[idx];

        if (applyArtist) art.artist = artist.trimmed();
        if (applyWorkKind) {
            art.workKind = workKindFromJson(workKind);
            if (art.workKind == WorkKind::Original) art.sourceSeries.clear();
        }
        if (applySeries && art.workKind == WorkKind::Derivative) {
            art.sourceSeries = sourceSeries.trimmed();
        }
        if (applyMediaKind) {
            art.setMediaKind(mediaKind == QStringLiteral("manga") ? ArtworkMediaKind::Manga : ArtworkMediaKind::Illustration);
        }
        for (const QString& t : cleanAddTags) {
            if (!Artwork::isReservedMediaTag(t) && !art.tags.contains(t)) {
                art.tags.append(t);
            }
        }
        for (const QString& c : cleanAddChars) {
            if (!art.characters.contains(c)) {
                art.characters.append(c);
            }
        }

        const bool modified = (art.artist != before.artist)
            || (art.workKind != before.workKind)
            || (art.sourceSeries != before.sourceSeries)
            || (art.tags != before.tags)
            || (art.characters != before.characters);
        if (modified) {
            undo.batchSnapshots.append({idx, before});
            art.updatedAt = now;
            ++changed;
        }
    }

    if (changed == 0) return;
    pushUndo(std::move(undo));
    saveLibrary();
    emit toastRequested(QStringLiteral("%1 件の作品を更新しました").arg(changed), true);
}

void LibraryStore::batchDeleteArtworks(const QStringList& artworkIds) {
    if (artworkIds.isEmpty()) return;
    QVector<int> indices;
    for (const QString& rawId : artworkIds) {
        const int idx = findArtworkIndex(rawId);
        if (idx >= 0 && !indices.contains(idx)) {
            indices.append(idx);
        }
    }
    if (indices.isEmpty()) return;
    std::sort(indices.begin(), indices.end(), std::greater<int>());

    UndoEntry undo;
    undo.kind = UndoEntry::Kind::BatchAction;
    undo.description = QStringLiteral("%1 件の作品を削除").arg(indices.size());

    const QDateTime now = QDateTime::currentDateTimeUtc();
    for (int idx : indices) {
        const Artwork art = m_artworks.at(idx);
        const QString normId = FolioUuid::normalize(art.id);
        if (!m_storage.moveArtworkToTrashDir(normId)) {
            m_storage.removeArtworkDirectory(normId);
        }
        m_storage.removeVisualAnalysis(normId);
        m_trashedArtworks.prepend(TrashedArtwork{art, now});
        undo.batchTrashedIds.append(normId);
        undo.batchSnapshots.append({idx, art});

        if (m_syncState.recordFor(normId).has_value()) {
            m_syncState.markPendingDeletion(normId, now);
        }
        if (FolioUuid::normalize(m_selectedArtworkId) == normId) {
            m_selectedArtworkId.clear();
            m_fullScreenPresentation = false;
        }
        if (FolioUuid::normalize(m_similarityAnchorId) == normId) {
            m_similarityAnchorId.clear();
        }
        m_artworks.removeAt(idx);
    }

    m_storage.saveSyncState(m_syncState);
    saveTrash();
    pushUndo(std::move(undo));
    emit navigationChanged();
    saveLibrary();
    emit toastRequested(QStringLiteral("%1 件をゴミ箱に移動しました").arg(indices.size()), true);
}

void LibraryStore::restoreFromTrash(const QString& artworkId) {
    const QString normId = FolioUuid::normalize(artworkId);
    int trashIdx = -1;
    for (int i = 0; i < m_trashedArtworks.size(); ++i) {
        if (FolioUuid::normalize(m_trashedArtworks.at(i).artwork.id) == normId) {
            trashIdx = i;
            break;
        }
    }
    if (trashIdx < 0) return;

    const TrashedArtwork item = m_trashedArtworks.takeAt(trashIdx);
    m_storage.restoreArtworkFromTrashDir(normId);
    m_syncState.clearPendingDeletion(normId);
    m_storage.saveSyncState(m_syncState);
    saveTrash();

    Artwork restored = item.artwork;
    restored.updatedAt = QDateTime::currentDateTimeUtc();
    if (findArtworkIndex(normId) < 0) {
        m_artworks.prepend(restored);
    }
    saveLibrary();
    if (restored.visualAnalysis.has_value()) {
        m_storage.saveVisualAnalysis(*restored.visualAnalysis, normId);
    } else {
        indexArtworkInBackground(normId);
    }
    emit toastRequested(QStringLiteral("「%1」を復元しました").arg(restored.displayTitle()), false);
}

void LibraryStore::permanentlyDeleteFromTrash(const QString& artworkId) {
    const QString normId = FolioUuid::normalize(artworkId);
    for (int i = 0; i < m_trashedArtworks.size(); ++i) {
        if (FolioUuid::normalize(m_trashedArtworks.at(i).artwork.id) == normId) {
            m_storage.removeTrashedArtworkDirectory(normId);
            m_trashedArtworks.removeAt(i);
            saveTrash();
            emit toastRequested(QStringLiteral("ゴミ箱から完全に削除しました"), false);
            return;
        }
    }
}

void LibraryStore::emptyTrash() {
    if (m_trashedArtworks.isEmpty()) return;
    for (const TrashedArtwork& item : m_trashedArtworks) {
        m_storage.removeTrashedArtworkDirectory(item.artwork.id);
    }
    m_trashedArtworks.clear();
    saveTrash();
    emit toastRequested(QStringLiteral("ゴミ箱を空にしました"), false);
}

bool LibraryStore::undo() {
    if (m_undoStack.isEmpty()) return false;
    const UndoEntry entry = m_undoStack.takeLast();
    emit undoStateChanged();

    struct UndoGuard {
        bool& flag;
        explicit UndoGuard(bool& f) : flag(f) { flag = true; }
        ~UndoGuard() { flag = false; }
    } guard(m_isUndoing);

    switch (entry.kind) {
    case UndoEntry::Kind::MetadataSnapshot: {
        const int idx = findArtworkIndex(entry.artworkId);
        if (idx < 0) return false;
        m_artworks[idx] = entry.previousArtwork;
        if (FolioUuid::normalize(m_selectedArtworkId) == FolioUuid::normalize(entry.artworkId)) {
            m_currentPageIndex = qBound(0, entry.previousPageIndex, qMax(0, m_artworks[idx].pageCount() - 1));
            emit viewerSessionChanged();
        }
        saveLibrary();
        emit navigationChanged();
        emit toastRequested(QStringLiteral("元に戻しました: %1").arg(entry.description), false);
        return true;
    }
    case UndoEntry::Kind::RestoreArtworkFromTrash: {
        const QString normId = FolioUuid::normalize(entry.artworkId);
        int trashIdx = -1;
        for (int i = 0; i < m_trashedArtworks.size(); ++i) {
            if (FolioUuid::normalize(m_trashedArtworks.at(i).artwork.id) == normId) {
                trashIdx = i;
                break;
            }
        }
        if (trashIdx < 0) return false;
        const TrashedArtwork item = m_trashedArtworks.takeAt(trashIdx);
        m_storage.restoreArtworkFromTrashDir(normId);
        m_syncState.clearPendingDeletion(normId);
        m_storage.saveSyncState(m_syncState);
        saveTrash();

        const int insertAt = qBound(0, entry.previousListIndex, static_cast<int>(m_artworks.size()));
        m_artworks.insert(insertAt, item.artwork);
        if (item.artwork.visualAnalysis.has_value()) {
            m_storage.saveVisualAnalysis(*item.artwork.visualAnalysis, normId);
        }
        saveLibrary();
        emit toastRequested(QStringLiteral("元に戻しました: %1").arg(entry.description), false);
        return true;
    }
    case UndoEntry::Kind::RestoreRemovedPage: {
        const int idx = findArtworkIndex(entry.artworkId);
        if (idx < 0) return false;
        if (!m_storage.restorePageFileFromTrashStaging(entry.stagedPagePath, entry.removedPage)) {
            return false;
        }
        m_artworks[idx] = entry.previousArtwork;
        if (FolioUuid::normalize(m_selectedArtworkId) == FolioUuid::normalize(entry.artworkId)) {
            m_currentPageIndex = qBound(0, entry.previousPageIndex, qMax(0, m_artworks[idx].pageCount() - 1));
            emit viewerSessionChanged();
        }
        saveLibrary();
        emit toastRequested(QStringLiteral("元に戻しました: ページ削除"), false);
        return true;
    }
    case UndoEntry::Kind::BatchAction: {
        if (!entry.batchTrashedIds.isEmpty()) {
            // Restore trashed items in ascending index order
            QVector<QPair<int, Artwork>> toRestore = entry.batchSnapshots;
            std::sort(toRestore.begin(), toRestore.end(), [](const auto& a, const auto& b) {
                return a.first < b.first;
            });
            for (const auto& pair : toRestore) {
                const QString normId = FolioUuid::normalize(pair.second.id);
                for (int i = 0; i < m_trashedArtworks.size(); ++i) {
                    if (FolioUuid::normalize(m_trashedArtworks.at(i).artwork.id) == normId) {
                        m_trashedArtworks.removeAt(i);
                        break;
                    }
                }
                m_storage.restoreArtworkFromTrashDir(normId);
                m_syncState.clearPendingDeletion(normId);
                if (pair.second.visualAnalysis.has_value()) {
                    m_storage.saveVisualAnalysis(*pair.second.visualAnalysis, normId);
                }
                const int insertAt = qBound(0, pair.first, static_cast<int>(m_artworks.size()));
                m_artworks.insert(insertAt, pair.second);
            }
            m_storage.saveSyncState(m_syncState);
            saveTrash();
        } else {
            for (const auto& pair : entry.batchSnapshots) {
                const int idx = findArtworkIndex(pair.second.id);
                if (idx >= 0) {
                    m_artworks[idx] = pair.second;
                }
            }
        }
        saveLibrary();
        emit navigationChanged();
        emit toastRequested(QStringLiteral("元に戻しました: %1").arg(entry.description), false);
        return true;
    }
    }
    return false;
}

bool LibraryStore::prepareImportFromUrls(const QList<QUrl>& urls) {
    const QStringList paths = LibraryStorage::expandImagePaths(urls);
    if (paths.isEmpty()) return false;

    clearPendingImport();
    m_pendingImportPaths = paths;
    m_pendingImportTitle = QFileInfo(paths.first()).completeBaseName();
    m_pendingImportMediaKind = paths.size() > 1 ? QStringLiteral("manga") : QStringLiteral("illustration");
    emit pendingImportChanged();
    emit openImportDialogRequested();
    return true;
}

bool LibraryStore::appendPendingImportFromUrls(const QList<QUrl>& urls) {
    const QStringList paths = LibraryStorage::expandImagePaths(urls);
    if (paths.isEmpty()) return false;

    QSet<QString> existing(m_pendingImportPaths.begin(), m_pendingImportPaths.end());
    int added = 0;
    for (const QString& p : paths) {
        if (!existing.contains(p)) {
            existing.insert(p);
            m_pendingImportPaths.append(p);
            ++added;
        }
    }
    if (added > 0) {
        if (m_pendingImportPaths.size() > 1 && m_pendingImportMediaKind.isEmpty()) {
            m_pendingImportMediaKind = QStringLiteral("manga");
        }
        emit pendingImportChanged();
    }
    return added > 0;
}

QString LibraryStore::handleDroppedUrls(const QList<QUrl>& urls, const QString& dropText) {
    if (!urls.isEmpty()) {
        if (prepareImportFromUrls(urls)) {
            return QStringLiteral("images");
        }
        for (const QUrl& u : urls) {
            const QString s = u.toString();
            if (XMediaDownloader::containsSupportedUrl(s)) {
                emit openXLinkWithUrlRequested(s);
                return QStringLiteral("link");
            }
        }
    }
    if (!dropText.trimmed().isEmpty() && XMediaDownloader::containsSupportedUrl(dropText)) {
        const auto extracted = XMediaDownloader::extractUrls(dropText);
        if (!extracted.isEmpty()) {
            emit openXLinkWithUrlRequested(extracted.first().toString());
            return QStringLiteral("link");
        }
    }
    return QStringLiteral("unsupported");
}

QString LibraryStore::importFromClipboard() {
    auto* cb = QApplication::clipboard();
    if (!cb) return QStringLiteral("empty");

    const QMimeData* mime = cb->mimeData();
    if (mime && mime->hasImage()) {
        const QImage img = cb->image();
        if (!img.isNull()) {
            QTemporaryDir stagingDir(QDir::tempPath() + QStringLiteral("/folio-clip-XXXXXX"));
            stagingDir.setAutoRemove(false);
            if (stagingDir.isValid()) {
                const QString filePath = QDir(stagingDir.path()).filePath(QStringLiteral("clipboard.png"));
                if (img.save(filePath, "PNG")) {
                    clearPendingImport();
                    m_pendingStagingDirectory = stagingDir.path();
                    m_pendingImportPaths = {filePath};
                    m_pendingImportTitle = QStringLiteral("クリップボード画像");
                    m_pendingImportMediaKind = QStringLiteral("illustration");
                    emit pendingImportChanged();
                    emit openImportDialogRequested();
                    return QStringLiteral("images");
                }
                stagingDir.remove();
            }
        }
    }

    if (mime && mime->hasUrls()) {
        const QList<QUrl> urls = mime->urls();
        if (prepareImportFromUrls(urls)) {
            return QStringLiteral("images");
        }
        for (const QUrl& u : urls) {
            if (XMediaDownloader::containsSupportedUrl(u.toString())) {
                emit openXLinkWithUrlRequested(u.toString());
                return QStringLiteral("link");
            }
        }
    }

    const QString text = cb->text().trimmed();
    if (!text.isEmpty() && XMediaDownloader::containsSupportedUrl(text)) {
        const auto extracted = XMediaDownloader::extractUrls(text);
        if (!extracted.isEmpty()) {
            emit openXLinkWithUrlRequested(extracted.first().toString());
            return QStringLiteral("link");
        }
    }
    return QStringLiteral("empty");
}

void LibraryStore::clearPendingImport() {
    if (!m_pendingStagingDirectory.isEmpty()) {
        QDir(m_pendingStagingDirectory).removeRecursively();
        m_pendingStagingDirectory.clear();
    }
    m_pendingImportPaths.clear();
    m_pendingImportTitle.clear();
    m_pendingImportArtist.clear();
    m_pendingImportWorkKind.clear();
    m_pendingImportMediaKind.clear();
    m_pendingImportTags.clear();
    m_pendingImportSourceUrl.clear();
    m_pendingImportSourceLabel.clear();
    m_pendingImportNote.clear();
    emit pendingImportChanged();
}

void LibraryStore::removePendingImportAt(int index) {
    if (index < 0 || index >= m_pendingImportPaths.size() || m_pendingImportPaths.size() <= 1) return;
    m_pendingImportPaths.removeAt(index);
    emit pendingImportChanged();
}

void LibraryStore::movePendingImport(int index, int direction) {
    const int target = index + direction;
    if (index < 0 || index >= m_pendingImportPaths.size() || target < 0 || target >= m_pendingImportPaths.size()) {
        return;
    }
    m_pendingImportPaths.move(index, target);
    emit pendingImportChanged();
}

QString LibraryStore::pendingImportThumbUrl(const QString& path) const {
    const QString encoded = QString::fromUtf8(QUrl::toPercentEncoding(path));
    return QStringLiteral("image://folio/thumb/220/%1").arg(encoded);
}

void LibraryStore::clearLinkDownloadError() {
    m_linkDownloadError.clear();
    m_showPixivLoginHint = false;
    emit linkDownloadChanged();
}

void LibraryStore::cancelXLinkDownload() {
    if (m_linkCancelFlag) {
        m_linkCancelFlag->store(true);
    }
    m_isLinkDownloading = false;
    emit linkDownloadChanged();
}

void LibraryStore::startXLinkDownload(const QString& inputText, bool quickAdd) {
    const QString query = inputText.trimmed();
    if (query.isEmpty() || m_isLinkDownloading) return;

    m_linkDownloadError.clear();
    m_showPixivLoginHint = false;
    m_isLinkDownloading = true;
    emit linkDownloadChanged();

    auto cancelFlag = std::make_shared<std::atomic<bool>>(false);
    m_linkCancelFlag = cancelFlag;
    const QString cookieHeader = m_pixivAuthService.cookieHeaderValue();
    QPointer<LibraryStore> self(this);

    QThread* thread = QThread::create([self, query, cookieHeader, quickAdd, cancelFlag]() {
        XMediaDownloader downloader;
        const XDownloadOutcome outcome = downloader.download(query, cookieHeader, cancelFlag.get());

        QMetaObject::invokeMethod(qApp, [self, outcome, quickAdd, cancelFlag]() {
            if (!self) {
                if (outcome.result.has_value() && !outcome.result->stagingDirectory.isEmpty()) {
                    QDir(outcome.result->stagingDirectory).removeRecursively();
                }
                return;
            }
            if (cancelFlag->load() || outcome.errorCode == XDownloadErrorCode::Cancelled) {
                self->m_isLinkDownloading = false;
                emit self->linkDownloadChanged();
                return;
            }

            self->m_isLinkDownloading = false;
            if (!outcome.ok || !outcome.result.has_value()) {
                self->m_linkDownloadError = outcome.errorMessage;
                self->m_showPixivLoginHint =
                    (outcome.errorCode == XDownloadErrorCode::PixivRestrictedOrLoginRequired)
                    || (outcome.errorCode == XDownloadErrorCode::PixivFetchFailed
                        && outcome.errorMessage.contains(QStringLiteral("再ログイン")));
                emit self->linkDownloadChanged();
                return;
            }

            const XDownloadResult& res = *outcome.result;
            if (quickAdd) {
                QVector<SourceLink> links;
                if (res.sourceLink.has_value()) links.append(*res.sourceLink);
                const QString createdId = self->createArtworkInternal(
                    res.imagePaths,
                    res.suggestedTitle,
                    res.suggestedArtist,
                    res.suggestedWorkKind.value_or(WorkKind::Original),
                    res.suggestedMediaKind.value_or(res.imagePaths.size() > 1 ? ArtworkMediaKind::Manga : ArtworkMediaKind::Illustration),
                    {},
                    {},
                    res.suggestedTags,
                    links,
                    res.note);
                if (!res.stagingDirectory.isEmpty()) {
                    QDir(res.stagingDirectory).removeRecursively();
                }
                if (!createdId.isEmpty()) {
                    self->openArtwork(createdId);
                    emit self->linkDownloadChanged();
                    emit self->linkQuickAddFinished();
                    emit self->toastRequested(QStringLiteral("リンクから作品を追加しました"), false);
                } else {
                    self->m_linkDownloadError = QStringLiteral("作品の保存に失敗しました。");
                    emit self->linkDownloadChanged();
                }
            } else {
                self->clearPendingImport();
                self->m_pendingImportPaths = res.imagePaths;
                self->m_pendingImportTitle = res.suggestedTitle;
                self->m_pendingImportArtist = res.suggestedArtist;
                self->m_pendingImportWorkKind = res.suggestedWorkKind.has_value()
                    ? workKindToJson(*res.suggestedWorkKind) : QString();
                self->m_pendingImportMediaKind = res.suggestedMediaKind.has_value()
                    ? (*res.suggestedMediaKind == ArtworkMediaKind::Manga ? QStringLiteral("manga") : QStringLiteral("illustration"))
                    : (res.imagePaths.size() > 1 ? QStringLiteral("manga") : QStringLiteral("illustration"));
                self->m_pendingImportTags = res.suggestedTags;
                if (res.sourceLink.has_value()) {
                    self->m_pendingImportSourceUrl = res.sourceLink->urlString;
                    self->m_pendingImportSourceLabel = res.sourceLink->label;
                }
                self->m_pendingImportNote = res.note;
                self->m_pendingStagingDirectory = res.stagingDirectory;
                emit self->pendingImportChanged();
                emit self->linkDownloadChanged();
                emit self->queuedImportReady();
            }
        }, Qt::QueuedConnection);
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

QStringList LibraryStore::suggestSingleValue(const QString& kind, const QString& query, const QString& currentValue) const {
    const QVector<CountedItem>& source = (kind == QStringLiteral("series")) ? m_cachedSeries : m_cachedArtists;
    QStringList candidates;
    candidates.reserve(source.size());
    for (const auto& item : source) candidates.append(item.name);

    QSet<QString> exclude;
    const QString cleanedCurrent = currentValue.trimmed();
    if (!cleanedCurrent.isEmpty()) exclude.insert(cleanedCurrent);
    return SuggestionHelper::filterSuggestions(candidates, query, exclude, 8);
}

QStringList LibraryStore::suggestTokenItems(const QString& kind, const QString& rawInput, const QStringList& exclude) const {
    const QVector<CountedItem>& source = (kind == QStringLiteral("character")) ? m_cachedCharacters : m_cachedTags;
    QStringList candidates;
    candidates.reserve(source.size());
    for (const auto& item : source) candidates.append(item.name);

    const QSet<QString> excl(exclude.begin(), exclude.end());
    const QString q = SuggestionHelper::extractActiveQuery(rawInput);
    return SuggestionHelper::filterSuggestions(candidates, q, excl, 8);
}

QStringList LibraryStore::suggestSearchTerms(const QString& query) const {
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    const QString lower = trimmed.toLower();
    QString prefix;
    QString activePart = trimmed;

    static const QStringList prefixes = {
        QStringLiteral("tag:"), QStringLiteral("artist:"), QStringLiteral("character:"), QStringLiteral("series:")
    };

    const int lastSpace = trimmed.lastIndexOf(QLatin1Char(' '));
    const QString head = lastSpace >= 0 ? trimmed.left(lastSpace + 1) : QString();
    const QString tail = lastSpace >= 0 ? trimmed.mid(lastSpace + 1) : trimmed;
    const int colon = tail.indexOf(QLatin1Char(':'));
    if (colon > 0) {
        const QString p = tail.left(colon + 1).toLower();
        activePart = tail.mid(colon + 1);
        prefix = p;
    } else {
        activePart = tail;
    }

    QStringList out;
    auto appendUnique = [&out, &head](const QString& suggestion) {
        const QString full = head + suggestion;
        if (!out.contains(full) && out.size() < 8) {
            out.append(full);
        }
    };

    if (prefix == QStringLiteral("tag:") || prefix == QStringLiteral("タグ:")) {
        for (const auto& item : m_cachedTags) {
            if (activePart.isEmpty() || item.name.toLower().contains(activePart.toLower())) {
                const QString val = item.name.contains(QLatin1Char(' '))
                    ? QStringLiteral("\"%1\"").arg(item.name) : item.name;
                appendUnique(prefix + val);
            }
        }
        return out;
    }
    if (prefix == QStringLiteral("artist:") || prefix == QStringLiteral("作者:")) {
        for (const auto& item : m_cachedArtists) {
            if (activePart.isEmpty() || item.name.toLower().contains(activePart.toLower())) {
                const QString val = item.name.contains(QLatin1Char(' '))
                    ? QStringLiteral("\"%1\"").arg(item.name) : item.name;
                appendUnique(prefix + val);
            }
        }
        return out;
    }
    if (prefix == QStringLiteral("character:") || prefix == QStringLiteral("キャラ:")) {
        for (const auto& item : m_cachedCharacters) {
            if (activePart.isEmpty() || item.name.toLower().contains(activePart.toLower())) {
                const QString val = item.name.contains(QLatin1Char(' '))
                    ? QStringLiteral("\"%1\"").arg(item.name) : item.name;
                appendUnique(prefix + val);
            }
        }
        return out;
    }
    if (prefix == QStringLiteral("series:") || prefix == QStringLiteral("原作:")) {
        for (const auto& item : m_cachedSeries) {
            if (activePart.isEmpty() || item.name.toLower().contains(activePart.toLower())) {
                const QString val = item.name.contains(QLatin1Char(' '))
                    ? QStringLiteral("\"%1\"").arg(item.name) : item.name;
                appendUnique(prefix + val);
            }
        }
        return out;
    }

    if (tail.size() >= 1 && !tail.contains(QLatin1Char(':'))) {
        for (const QString& p : prefixes) {
            if (p.startsWith(lower) && p != lower) {
                appendUnique(p);
            }
        }
    }

    const QString qLower = activePart.toLower();
    for (const auto& item : m_cachedTags) {
        if (item.name.toLower().contains(qLower)) {
            const QString val = item.name.contains(QLatin1Char(' '))
                ? QStringLiteral("tag:\"%1\"").arg(item.name)
                : QStringLiteral("tag:%1").arg(item.name);
            appendUnique(val);
        }
    }
    for (const auto& item : m_cachedArtists) {
        if (item.name.toLower().contains(qLower)) {
            const QString val = item.name.contains(QLatin1Char(' '))
                ? QStringLiteral("artist:\"%1\"").arg(item.name)
                : QStringLiteral("artist:%1").arg(item.name);
            appendUnique(val);
        }
    }
    for (const auto& item : m_cachedCharacters) {
        if (item.name.toLower().contains(qLower)) {
            const QString val = item.name.contains(QLatin1Char(' '))
                ? QStringLiteral("character:\"%1\"").arg(item.name)
                : QStringLiteral("character:%1").arg(item.name);
            appendUnique(val);
        }
    }
    return out;
}

QString LibraryStore::extractActiveQuery(const QString& rawInput) const {
    return SuggestionHelper::extractActiveQuery(rawInput);
}

QString LibraryStore::stripActiveQuery(const QString& rawInput) const {
    return SuggestionHelper::stripActiveQuery(rawInput);
}

bool LibraryStore::aiModelReady() const { return m_visualAnalyzer.modelManager().isReady(); }
bool LibraryStore::onnxRuntimeAvailable() const { return m_visualAnalyzer.isOnnxRuntimeAvailable(); }

void LibraryStore::reindexAllArtworks() {
    QStringList ids;
    ids.reserve(m_artworks.size());
    for (const auto& a : m_artworks) ids.append(a.id);
    runBatchIndexing(ids);
}

void LibraryStore::scheduleMissingVisualAnalysis() {
    QStringList missing;
    const bool clipReady = m_visualAnalyzer.isSemanticModelReady();
    for (const Artwork& art : m_artworks) {
        if (!art.coverPage()) continue;
        if (!art.visualAnalysis.has_value()) {
            missing.append(art.id);
        } else if (clipReady && art.visualAnalysis->featureVector.isEmpty()) {
            missing.append(art.id);
        }
    }
    if (!missing.isEmpty()) {
        runBatchIndexing(missing);
    }
}

void LibraryStore::indexArtworkInBackground(const QString& artworkId) {
    const int idx = findArtworkIndex(artworkId);
    if (idx < 0 || !m_artworks.at(idx).coverPage()) return;
    const QString filePath = m_storage.filePathForPage(*m_artworks.at(idx).coverPage());
    const QString normId = FolioUuid::normalize(artworkId);
    QPointer<LibraryStore> self(this);

    QThread* thread = QThread::create([self, normId, filePath]() {
        if (!self) return;
        const auto analysis = self->m_visualAnalyzer.analyzeImageFile(filePath);
        if (!analysis.has_value()) return;
        QMetaObject::invokeMethod(qApp, [self, normId, analysis]() {
            if (!self) return;
            const int i = self->findArtworkIndex(normId);
            if (i >= 0) {
                self->m_artworks[i].visualAnalysis = analysis;
                self->m_storage.saveVisualAnalysis(*analysis, normId);
                if (FolioUuid::normalize(self->m_selectedArtworkId) == normId) {
                    emit self->selectedArtworkChanged();
                }
            }
        }, Qt::QueuedConnection);
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void LibraryStore::runBatchIndexing(const QStringList& ids) {
    if (m_indexCancelFlag) m_indexCancelFlag->store(true);
    if (ids.isEmpty()) {
        m_isIndexingInBackground = false;
        m_indexingCompleted = 0;
        m_indexingTotal = 0;
        emit indexingChanged();
        return;
    }

    auto cancelFlag = std::make_shared<std::atomic<bool>>(false);
    m_indexCancelFlag = cancelFlag;
    m_isIndexingInBackground = true;
    m_indexingTotal = static_cast<int>(ids.size());
    m_indexingCompleted = 0;
    emit indexingChanged();

    QVector<QPair<QString, QString>> tasks;
    for (const QString& id : ids) {
        const int idx = findArtworkIndex(id);
        if (idx >= 0 && m_artworks.at(idx).coverPage()) {
            tasks.append({m_artworks.at(idx).id, m_storage.filePathForPage(*m_artworks.at(idx).coverPage())});
        }
    }

    QPointer<LibraryStore> self(this);
    QThread* thread = QThread::create([self, tasks, cancelFlag]() {
        for (int i = 0; i < tasks.size(); ++i) {
            if (cancelFlag->load() || !self) break;
            const auto& [artId, filePath] = tasks.at(i);
            const auto analysis = self->m_visualAnalyzer.analyzeImageFile(filePath);
            QMetaObject::invokeMethod(qApp, [self, artId, analysis, cancelFlag]() {
                if (!self || cancelFlag->load()) return;
                if (analysis.has_value()) {
                    const int idx = self->findArtworkIndex(artId);
                    if (idx >= 0) {
                        self->m_artworks[idx].visualAnalysis = analysis;
                        self->m_storage.saveVisualAnalysis(*analysis, artId);
                        if (FolioUuid::normalize(self->m_selectedArtworkId) == FolioUuid::normalize(artId)) {
                            emit self->selectedArtworkChanged();
                        }
                    }
                }
                self->m_indexingCompleted += 1;
                emit self->indexingChanged();
            }, Qt::QueuedConnection);
        }

        QMetaObject::invokeMethod(qApp, [self, cancelFlag]() {
            if (!self || cancelFlag->load()) return;
            self->m_isIndexingInBackground = false;
            emit self->indexingChanged();
        }, Qt::QueuedConnection);
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void LibraryStore::downloadAiModels() {
    if (m_isDownloadingAiModel) return;

    auto cancelFlag = std::make_shared<std::atomic<bool>>(false);
    m_modelDownloadCancelFlag = cancelFlag;
    m_isDownloadingAiModel = true;
    m_aiModelDownloadProgress = 0.0;
    const bool alreadyPresent = aiModelReady();
    m_aiModelDownloadMessage = alreadyPresent
        ? QStringLiteral("導入済みモデルの整合性を検証しています...")
        : QStringLiteral("AI検索モデルを準備しています...");
    emit aiModelChanged();

    QPointer<LibraryStore> self(this);
    const ClipModelManager mgr = m_visualAnalyzer.modelManager();

    QThread* thread = QThread::create([self, mgr, cancelFlag, alreadyPresent]() {
        QString err;
        bool ok = true;
        if (alreadyPresent) {
            QString verifyErr;
            if (!mgr.verifyChecksums(&verifyErr)) {
                // Remove corrupted files and re-download
                for (const ModelFileSpec& spec : ClipModelManager::requiredFiles()) {
                    QFile::remove(QDir(mgr.modelsDirectory()).filePath(spec.fileName));
                }
                ok = mgr.ensureModelsDownloaded(
                    [self, cancelFlag](const QString& msg, double progress) {
                        if (cancelFlag->load() || !self) return;
                        QMetaObject::invokeMethod(qApp, [self, msg, progress]() {
                            if (!self) return;
                            self->m_aiModelDownloadMessage = msg;
                            self->m_aiModelDownloadProgress = progress;
                            emit self->aiModelChanged();
                        }, Qt::QueuedConnection);
                    },
                    cancelFlag.get(),
                    &err);
            }
        } else {
            ok = mgr.ensureModelsDownloaded(
                [self, cancelFlag](const QString& msg, double progress) {
                    if (cancelFlag->load() || !self) return;
                    QMetaObject::invokeMethod(qApp, [self, msg, progress]() {
                        if (!self) return;
                        self->m_aiModelDownloadMessage = msg;
                        self->m_aiModelDownloadProgress = progress;
                        emit self->aiModelChanged();
                    }, Qt::QueuedConnection);
                },
                cancelFlag.get(),
                &err);
        }

        QMetaObject::invokeMethod(qApp, [self, ok, err, alreadyPresent]() {
            if (!self) return;
            self->m_isDownloadingAiModel = false;
            if (!ok) {
                self->m_aiModelDownloadMessage = err;
                if (!err.isEmpty() && err != QStringLiteral("キャンセルされました。")) {
                    self->setLastErrorMessage(err);
                }
            } else {
                self->m_aiModelDownloadProgress = 1.0;
                self->m_aiModelDownloadMessage = alreadyPresent
                    ? QStringLiteral("モデルファイルの検証が完了しました（正常）")
                    : QStringLiteral("AI検索モデルの準備が完了しました");
                self->scheduleMissingVisualAnalysis();
            }
            emit self->aiModelChanged();
        }, Qt::QueuedConnection);
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void LibraryStore::cancelAiModelDownload() {
    if (m_modelDownloadCancelFlag) {
        m_modelDownloadCancelFlag->store(true);
    }
    m_isDownloadingAiModel = false;
    emit aiModelChanged();
}

QString LibraryStore::lastSyncedAtText() const {
    if (!m_syncState.lastSyncedAt.has_value() || !m_syncState.lastSyncedAt->isValid()) {
        return {};
    }
    return m_syncState.lastSyncedAt->toLocalTime().toString(QStringLiteral("yyyy/MM/dd HH:mm"));
}

QString LibraryStore::driveRootFolderUrl() const {
    if (m_syncState.rootFolderId.trimmed().isEmpty()) return {};
    return QStringLiteral("https://drive.google.com/drive/folders/%1").arg(m_syncState.rootFolderId);
}

void LibraryStore::performLaunchSyncIfNeeded() {
    if (m_hasPerformedLaunchSync) return;
    m_hasPerformedLaunchSync = true;
    if (m_authService.isSignedIn() && m_authService.autoSyncEnabled()) {
        syncWithGoogleDrive(false);
    }
}

void LibraryStore::scheduleAutoSyncIfNeeded() {
    if (m_authService.isSignedIn() && m_authService.autoSyncEnabled()) {
        m_autoSyncTimer.start();
    }
}

void LibraryStore::signInToGoogleDrive() {
    if (isSyncing()) return;
    m_syncStatusKind = QStringLiteral("authenticating");
    m_syncStatusMessage = QStringLiteral("ブラウザで Google 認証を完了してください...");
    emit syncChanged();

    QPointer<LibraryStore> self(this);
    QThread* thread = QThread::create([self]() {
        if (!self) return;
        const GoogleAuthResult res = self->m_authService.signInInteractive();
        QMetaObject::invokeMethod(qApp, [self, res]() {
            if (!self) return;
            if (!res.ok) {
                self->m_syncStatusKind = QStringLiteral("error");
                self->m_syncStatusMessage = SyncErrorFormatter::formatRawMessage(res.errorMessage);
                emit self->syncChanged();
                return;
            }
            self->m_syncStatusKind = QStringLiteral("idle");
            self->m_syncStatusMessage.clear();
            emit self->syncChanged();
            self->syncWithGoogleDrive(true);
        }, Qt::QueuedConnection);
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void LibraryStore::signOutFromGoogleDrive() {
    m_autoSyncTimer.stop();
    m_authService.signOut();
    m_syncState = SyncState();
    m_syncState.deviceId = FolioUuid::create();
    m_storage.saveSyncState(m_syncState);
    m_syncStatusKind = QStringLiteral("idle");
    m_syncStatusMessage.clear();
    emit syncChanged();
}

void LibraryStore::syncWithGoogleDrive(bool userInitiated) {
    if (isSyncing()) return;
    if (!m_authService.isSignedIn()) {
        if (userInitiated) {
            emit openSyncDialogRequested();
        }
        return;
    }

    m_autoSyncTimer.stop();
    m_syncStatusKind = QStringLiteral("syncing");
    m_syncStatusMessage = QStringLiteral("同期の準備をしています...");
    emit syncChanged();

    const QVector<Artwork> snapshotArtworks = m_artworks;
    const SyncState snapshotState = m_syncState;
    QPointer<LibraryStore> self(this);

    QThread* thread = QThread::create([self, snapshotArtworks, snapshotState, userInitiated]() {
        if (!self) return;
        GoogleDriveClient client([self](QString* errOut) -> std::optional<QString> {
            if (!self) return std::nullopt;
            return self->m_authService.validAccessToken(errOut);
        });

        LibrarySyncEngine engine(client);
        const SyncExecutionResult result = engine.sync(
            snapshotArtworks,
            snapshotState,
            self->m_storage,
            [self](const QString& msg) {
                QMetaObject::invokeMethod(qApp, [self, msg]() {
                    if (!self) return;
                    self->m_syncStatusMessage = msg;
                    emit self->syncChanged();
                }, Qt::QueuedConnection);
            });

        QMetaObject::invokeMethod(qApp, [self, snapshotArtworks, result, userInitiated]() {
            if (!self) return;
            if (!result.ok) {
                const QString msg = result.statusCode > 0
                    ? SyncErrorFormatter::formatHttpStatus(result.statusCode, result.errorMessage)
                    : SyncErrorFormatter::formatRawMessage(result.errorMessage);
                self->m_syncStatusKind = QStringLiteral("error");
                self->m_syncStatusMessage = msg;
                emit self->syncChanged();
                if (userInitiated) {
                    self->setLastErrorMessage(QStringLiteral("Google Drive 同期エラー: %1").arg(msg));
                }
                return;
            }

            // Preserve any local mutations made while network requests were in flight
            QMap<QString, Artwork> beforeById;
            for (const Artwork& a : snapshotArtworks) beforeById.insert(a.id, a);

            QVector<Artwork> merged = result.artworks;
            QSet<QString> mergedIds;
            for (const Artwork& a : merged) mergedIds.insert(a.id);

            for (const Artwork& current : self->m_artworks) {
                if (beforeById.contains(current.id)) {
                    const Artwork& before = beforeById[current.id];
                    if (current.updatedAt > before.updatedAt) {
                        for (int i = 0; i < merged.size(); ++i) {
                            if (merged[i].id == current.id && current.updatedAt >= merged[i].updatedAt) {
                                merged[i] = current;
                                break;
                            }
                        }
                    }
                } else if (!result.syncState.pendingDeletionDate(current.id).has_value()
                           && !mergedIds.contains(current.id)) {
                    merged.prepend(current);
                    mergedIds.insert(current.id);
                }
            }

            self->m_artworks = merged;
            self->m_syncState = result.syncState;
            self->m_storage.saveSyncState(self->m_syncState);

            if (!self->m_selectedArtworkId.isEmpty() && self->findArtworkIndex(self->m_selectedArtworkId) < 0) {
                self->m_selectedArtworkId.clear();
                self->m_fullScreenPresentation = false;
                emit self->viewerSessionChanged();
            }
            if (!self->m_similarityAnchorId.isEmpty() && self->findArtworkIndex(self->m_similarityAnchorId) < 0) {
                self->m_similarityAnchorId.clear();
            }

            auto prune = [self](QVector<NavigationSnapshot>& stack) {
                stack.erase(std::remove_if(stack.begin(), stack.end(), [self](const NavigationSnapshot& s) {
                    return !self->isSnapshotValid(s);
                }), stack.end());
            };
            prune(self->m_backStack);
            prune(self->m_forwardStack);

            self->saveLibrary(false);
            self->m_syncStatusKind = QStringLiteral("succeeded");
            self->m_syncStatusMessage = result.summary.summaryText();
            emit self->navigationChanged();
            emit self->syncChanged();

            if (!result.artworkIdsNeedingVisualIndex.isEmpty()) {
                self->scheduleMissingVisualAnalysis();
            }
        }, Qt::QueuedConnection);
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void LibraryStore::setLastErrorMessage(const QString& msg) {
    if (msg == m_lastErrorMessage) return;
    m_lastErrorMessage = msg;
    emit errorMessageChanged();
}

void LibraryStore::copyToClipboard(const QString& text) const {
    if (auto* cb = QApplication::clipboard()) {
        cb->setText(text);
    }
}

QString LibraryStore::clipboardText() const {
    if (auto* cb = QApplication::clipboard()) {
        return cb->text();
    }
    return {};
}

bool LibraryStore::clipboardHasSupportedUrl() const {
    return XMediaDownloader::containsSupportedUrl(clipboardText());
}

void LibraryStore::openExternalUrl(const QString& urlString) const {
    const QUrl url = QUrl::fromUserInput(urlString.trimmed());
    if (url.isValid()) {
        QDesktopServices::openUrl(url);
    }
}

} // namespace folio
