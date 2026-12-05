#pragma once

#include "ai/OnnxVisualAnalyzer.hpp"
#include "ai/SemanticSearchEngine.hpp"
#include "core/ArtworkModels.hpp"
#include "network/GoogleAuthService.hpp"
#include "network/PixivAuthService.hpp"
#include "network/XMediaDownloader.hpp"
#include "storage/LibraryStorage.hpp"
#include "store/ArtworkListModel.hpp"

#include <QMap>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <atomic>
#include <memory>

namespace folio {

struct NavigationSnapshot {
    SidebarFilter selectedFilter;
    MediaKindFilter selectedMediaKindFilter = MediaKindFilter::All;
    QString selectedArtworkId;
    QString similarityAnchorId;
    QString searchText;

    bool operator==(const NavigationSnapshot& other) const = default;
};

class LibraryStore : public QObject {
    Q_OBJECT

    Q_PROPERTY(ArtworkListModel* filteredModel READ filteredModel CONSTANT)
    Q_PROPERTY(GoogleAuthService* authService READ authService CONSTANT)
    Q_PROPERTY(PixivAuthService* pixivAuthService READ pixivAuthService CONSTANT)

    Q_PROPERTY(int totalArtworkCount READ totalArtworkCount NOTIFY libraryChanged)
    Q_PROPERTY(int filteredArtworkCount READ filteredArtworkCount NOTIFY filteredChanged)
    Q_PROPERTY(int favoritesCount READ favoritesCount NOTIFY libraryChanged)
    Q_PROPERTY(int originalCount READ originalCount NOTIFY libraryChanged)
    Q_PROPERTY(int derivativeCount READ derivativeCount NOTIFY libraryChanged)
    Q_PROPERTY(int multiPageCount READ multiPageCount NOTIFY libraryChanged)

    Q_PROPERTY(QVariantList allSeries READ allSeriesVariant NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList allCharacters READ allCharactersVariant NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList allArtists READ allArtistsVariant NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList allTags READ allTagsVariant NOTIFY libraryChanged)

    Q_PROPERTY(QString selectedFilterType READ selectedFilterType NOTIFY navigationChanged)
    Q_PROPERTY(QString selectedFilterValue READ selectedFilterValue NOTIFY navigationChanged)
    Q_PROPERTY(QString navigationTitle READ navigationTitle NOTIFY navigationChanged)
    Q_PROPERTY(QString navigationSubtitle READ navigationSubtitle NOTIFY navigationChanged)
    Q_PROPERTY(QString filterContextKey READ filterContextKey NOTIFY filteredChanged)

    Q_PROPERTY(QString selectedMediaKindFilter READ selectedMediaKindFilterStr WRITE setSelectedMediaKindFilterStr NOTIFY navigationChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY navigationChanged)
    Q_PROPERTY(QString sortOrder READ sortOrderStr WRITE setSortOrderStr NOTIFY navigationChanged)
    Q_PROPERTY(QString selectedArtworkId READ selectedArtworkId NOTIFY navigationChanged)
    Q_PROPERTY(bool hasSelectedArtwork READ hasSelectedArtwork NOTIFY navigationChanged)
    Q_PROPERTY(QString similarityAnchorId READ similarityAnchorId NOTIFY navigationChanged)
    Q_PROPERTY(QString similarityAnchorTitle READ similarityAnchorTitle NOTIFY navigationChanged)

    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY navigationChanged)
    Q_PROPERTY(bool canGoForward READ canGoForward NOTIFY navigationChanged)

    // Selected artwork inspector properties
    Q_PROPERTY(QVariantMap selectedArtwork READ selectedArtworkMap NOTIFY selectedArtworkChanged)
    Q_PROPERTY(QVariantList selectedArtworkPages READ selectedArtworkPagesVariant NOTIFY selectedArtworkChanged)
    Q_PROPERTY(QVariantList selectedArtworkLinks READ selectedArtworkLinksVariant NOTIFY selectedArtworkChanged)

    // Viewer session state (persisted layout & inspector)
    Q_PROPERTY(QString viewerLayoutMode READ viewerLayoutModeStr WRITE setViewerLayoutModeStr NOTIFY viewerSessionChanged)
    Q_PROPERTY(int currentPageIndex READ currentPageIndex WRITE setCurrentPageIndex NOTIFY viewerSessionChanged)
    Q_PROPERTY(double zoomScale READ zoomScale WRITE setZoomScale NOTIFY viewerSessionChanged)
    Q_PROPERTY(bool inspectorVisible READ inspectorVisible WRITE setInspectorVisible NOTIFY viewerSessionChanged)
    Q_PROPERTY(bool fullScreenPresentation READ fullScreenPresentation WRITE setFullScreenPresentation NOTIFY viewerSessionChanged)

    // Persistent UI settings
    Q_PROPERTY(QString themePreference READ themePreference WRITE setThemePreference NOTIFY uiSettingsChanged)
    Q_PROPERTY(double thumbnailSize READ thumbnailSize WRITE setThumbnailSize NOTIFY uiSettingsChanged)
    Q_PROPERTY(bool sidebarLibraryExpanded READ sidebarLibraryExpanded WRITE setSidebarLibraryExpanded NOTIFY uiSettingsChanged)
    Q_PROPERTY(bool sidebarKindExpanded READ sidebarKindExpanded WRITE setSidebarKindExpanded NOTIFY uiSettingsChanged)
    Q_PROPERTY(bool sidebarSeriesExpanded READ sidebarSeriesExpanded WRITE setSidebarSeriesExpanded NOTIFY uiSettingsChanged)
    Q_PROPERTY(bool sidebarCharactersExpanded READ sidebarCharactersExpanded WRITE setSidebarCharactersExpanded NOTIFY uiSettingsChanged)
    Q_PROPERTY(bool sidebarArtistsExpanded READ sidebarArtistsExpanded WRITE setSidebarArtistsExpanded NOTIFY uiSettingsChanged)
    Q_PROPERTY(bool sidebarTagsExpanded READ sidebarTagsExpanded WRITE setSidebarTagsExpanded NOTIFY uiSettingsChanged)

    // Pending import state
    Q_PROPERTY(QStringList pendingImportPaths READ pendingImportPaths NOTIFY pendingImportChanged)
    Q_PROPERTY(QString pendingImportTitle READ pendingImportTitle NOTIFY pendingImportChanged)
    Q_PROPERTY(QString pendingImportArtist READ pendingImportArtist NOTIFY pendingImportChanged)
    Q_PROPERTY(QString pendingImportWorkKind READ pendingImportWorkKindStr NOTIFY pendingImportChanged)
    Q_PROPERTY(QString pendingImportMediaKind READ pendingImportMediaKindStr NOTIFY pendingImportChanged)
    Q_PROPERTY(QStringList pendingImportTags READ pendingImportTags NOTIFY pendingImportChanged)
    Q_PROPERTY(QString pendingImportSourceUrl READ pendingImportSourceUrl NOTIFY pendingImportChanged)
    Q_PROPERTY(QString pendingImportSourceLabel READ pendingImportSourceLabel NOTIFY pendingImportChanged)
    Q_PROPERTY(QString pendingImportNote READ pendingImportNote NOTIFY pendingImportChanged)

    // X / pixiv link download state
    Q_PROPERTY(bool isLinkDownloading READ isLinkDownloading NOTIFY linkDownloadChanged)
    Q_PROPERTY(QString linkDownloadError READ linkDownloadError NOTIFY linkDownloadChanged)
    Q_PROPERTY(bool showPixivLoginHint READ showPixivLoginHint NOTIFY linkDownloadChanged)

    // Background indexing & AI model state
    Q_PROPERTY(bool isIndexingInBackground READ isIndexingInBackground NOTIFY indexingChanged)
    Q_PROPERTY(int indexingCompleted READ indexingCompleted NOTIFY indexingChanged)
    Q_PROPERTY(int indexingTotal READ indexingTotal NOTIFY indexingChanged)
    Q_PROPERTY(bool aiModelReady READ aiModelReady NOTIFY aiModelChanged)
    Q_PROPERTY(bool onnxRuntimeAvailable READ onnxRuntimeAvailable NOTIFY aiModelChanged)
    Q_PROPERTY(bool isDownloadingAiModel READ isDownloadingAiModel NOTIFY aiModelChanged)
    Q_PROPERTY(double aiModelDownloadProgress READ aiModelDownloadProgress NOTIFY aiModelChanged)
    Q_PROPERTY(QString aiModelDownloadMessage READ aiModelDownloadMessage NOTIFY aiModelChanged)
    Q_PROPERTY(QString aiModelLicenseSummary READ aiModelLicenseSummary CONSTANT)

    // Google Drive sync state
    Q_PROPERTY(bool isSyncing READ isSyncing NOTIFY syncChanged)
    Q_PROPERTY(QString syncStatusKind READ syncStatusKind NOTIFY syncChanged)
    Q_PROPERTY(QString syncStatusMessage READ syncStatusMessage NOTIFY syncChanged)
    Q_PROPERTY(QString lastSyncedAtText READ lastSyncedAtText NOTIFY syncChanged)
    Q_PROPERTY(int syncedArtworkCount READ syncedArtworkCount NOTIFY syncChanged)
    Q_PROPERTY(QString driveRootFolderUrl READ driveRootFolderUrl NOTIFY syncChanged)

    Q_PROPERTY(QString lastErrorMessage READ lastErrorMessage WRITE setLastErrorMessage NOTIFY errorMessageChanged)

public:
    explicit LibraryStore(QString storageRootDir = {}, QObject* parent = nullptr);
    ~LibraryStore() override;

    ArtworkListModel* filteredModel() { return &m_filteredModel; }
    GoogleAuthService* authService() { return &m_authService; }
    PixivAuthService* pixivAuthService() { return &m_pixivAuthService; }

    int totalArtworkCount() const { return static_cast<int>(m_artworks.size()); }
    int filteredArtworkCount() const { return m_filteredModel.rowCount(); }
    int favoritesCount() const;
    int originalCount() const;
    int derivativeCount() const;
    int multiPageCount() const;

    QVariantList allSeriesVariant() const;
    QVariantList allCharactersVariant() const;
    QVariantList allArtistsVariant() const;
    QVariantList allTagsVariant() const;

    QString selectedFilterType() const;
    QString selectedFilterValue() const { return m_selectedFilter.value; }
    QString navigationTitle() const;
    QString navigationSubtitle() const;
    QString filterContextKey() const;

    QString selectedMediaKindFilterStr() const { return mediaKindFilterToString(m_selectedMediaKindFilter); }
    void setSelectedMediaKindFilterStr(const QString& raw);

    QString searchText() const { return m_searchText; }
    void setSearchText(const QString& text);

    QString sortOrderStr() const { return sortOrderToString(m_sortOrder); }
    void setSortOrderStr(const QString& raw);

    QString selectedArtworkId() const { return m_selectedArtworkId; }
    bool hasSelectedArtwork() const { return findArtworkIndex(m_selectedArtworkId) >= 0; }
    QString similarityAnchorId() const { return m_similarityAnchorId; }
    QString similarityAnchorTitle() const;

    bool canGoBack() const { return !m_backStack.isEmpty(); }
    bool canGoForward() const { return !m_forwardStack.isEmpty(); }

    QVariantMap selectedArtworkMap() const;
    QVariantList selectedArtworkPagesVariant() const;
    QVariantList selectedArtworkLinksVariant() const;

    QString viewerLayoutModeStr() const { return viewerLayoutToString(m_viewerLayoutMode); }
    void setViewerLayoutModeStr(const QString& raw);
    int currentPageIndex() const { return m_currentPageIndex; }
    void setCurrentPageIndex(int idx);
    double zoomScale() const { return m_zoomScale; }
    void setZoomScale(double scale);
    bool inspectorVisible() const { return m_inspectorVisible; }
    void setInspectorVisible(bool visible);
    bool fullScreenPresentation() const { return m_fullScreenPresentation; }
    void setFullScreenPresentation(bool full);

    QString themePreference() const { return m_themePreference; }
    void setThemePreference(const QString& pref);
    double thumbnailSize() const { return m_thumbnailSize; }
    void setThumbnailSize(double sz);

    bool sidebarLibraryExpanded() const { return m_sidebarLibraryExpanded; }
    void setSidebarLibraryExpanded(bool v);
    bool sidebarKindExpanded() const { return m_sidebarKindExpanded; }
    void setSidebarKindExpanded(bool v);
    bool sidebarSeriesExpanded() const { return m_sidebarSeriesExpanded; }
    void setSidebarSeriesExpanded(bool v);
    bool sidebarCharactersExpanded() const { return m_sidebarCharactersExpanded; }
    void setSidebarCharactersExpanded(bool v);
    bool sidebarArtistsExpanded() const { return m_sidebarArtistsExpanded; }
    void setSidebarArtistsExpanded(bool v);
    bool sidebarTagsExpanded() const { return m_sidebarTagsExpanded; }
    void setSidebarTagsExpanded(bool v);

    QStringList pendingImportPaths() const { return m_pendingImportPaths; }
    QString pendingImportTitle() const { return m_pendingImportTitle; }
    QString pendingImportArtist() const { return m_pendingImportArtist; }
    QString pendingImportWorkKindStr() const { return m_pendingImportWorkKind; }
    QString pendingImportMediaKindStr() const { return m_pendingImportMediaKind; }
    QStringList pendingImportTags() const { return m_pendingImportTags; }
    QString pendingImportSourceUrl() const { return m_pendingImportSourceUrl; }
    QString pendingImportSourceLabel() const { return m_pendingImportSourceLabel; }
    QString pendingImportNote() const { return m_pendingImportNote; }

    bool isLinkDownloading() const { return m_isLinkDownloading; }
    QString linkDownloadError() const { return m_linkDownloadError; }
    bool showPixivLoginHint() const { return m_showPixivLoginHint; }

    bool isIndexingInBackground() const { return m_isIndexingInBackground; }
    int indexingCompleted() const { return m_indexingCompleted; }
    int indexingTotal() const { return m_indexingTotal; }
    bool aiModelReady() const;
    bool onnxRuntimeAvailable() const;
    bool isDownloadingAiModel() const { return m_isDownloadingAiModel; }
    double aiModelDownloadProgress() const { return m_aiModelDownloadProgress; }
    QString aiModelDownloadMessage() const { return m_aiModelDownloadMessage; }
    QString aiModelLicenseSummary() const { return QString::fromLatin1(ClipModelManager::LicenseSummary); }

    bool isSyncing() const { return m_syncStatusKind == QStringLiteral("authenticating") || m_syncStatusKind == QStringLiteral("syncing"); }
    QString syncStatusKind() const { return m_syncStatusKind; }
    QString syncStatusMessage() const { return m_syncStatusMessage; }
    QString lastSyncedAtText() const;
    int syncedArtworkCount() const { return m_syncState.syncedArtworks.size(); }
    QString driveRootFolderUrl() const;

    QString lastErrorMessage() const { return m_lastErrorMessage; }
    void setLastErrorMessage(const QString& msg);

    // Navigation & Viewer actions
    Q_INVOKABLE void openArtwork(const QString& artworkId);
    Q_INVOKABLE void closeArtwork();
    Q_INVOKABLE void navigateToFilter(const QString& filterType, const QString& value = {});
    Q_INVOKABLE void goBack();
    Q_INVOKABLE void goForward();
    Q_INVOKABLE void findSimilarArtworks(const QString& artworkId);
    Q_INVOKABLE void clearSimilaritySearch();

    Q_INVOKABLE void jumpToPage(int index);
    Q_INVOKABLE void zoomIn();
    Q_INVOKABLE void zoomOut();
    Q_INVOKABLE void resetZoom();
    Q_INVOKABLE void toggleDoubleClickZoom();
    Q_INVOKABLE double computeWheelZoomScale(double currentScale, double deltaY) const;
    Q_INVOKABLE int computeSwipePageTurnDirection(double dx, double dy, double zoom) const;
    Q_INVOKABLE double savedGridOffset(const QString& contextKey) const;
    Q_INVOKABLE void saveGridOffset(const QString& contextKey, double offset);

    // Artwork CRUD & mutations
    Q_INVOKABLE bool commitPendingImport(
        bool importAsSingle,
        const QString& title,
        const QString& artist,
        const QString& workKind,
        const QString& mediaKind,
        const QString& sourceSeries,
        const QStringList& characters,
        const QStringList& tags,
        const QString& sourceUrl,
        const QString& sourceLabel,
        const QString& note);

    Q_INVOKABLE void updateSelectedTitle(const QString& title);
    Q_INVOKABLE void updateSelectedArtist(const QString& artist);
    Q_INVOKABLE void updateSelectedMediaKind(const QString& mediaKind);
    Q_INVOKABLE void updateSelectedWorkKind(const QString& workKind);
    Q_INVOKABLE void updateSelectedSourceSeries(const QString& series);
    Q_INVOKABLE void updateSelectedNote(const QString& note);
    Q_INVOKABLE void toggleFavorite(const QString& artworkId);
    Q_INVOKABLE void addTagToSelected(const QString& tag);
    Q_INVOKABLE void removeTagFromSelected(const QString& tag);
    Q_INVOKABLE void addCharacterToSelected(const QString& character);
    Q_INVOKABLE void removeCharacterFromSelected(const QString& character);
    Q_INVOKABLE void addSourceLinkToSelected(const QString& url, const QString& label);
    Q_INVOKABLE void removeSourceLinkFromSelected(const QString& linkId);
    Q_INVOKABLE void appendPagesFromUrls(const QList<QUrl>& urls, const QString& artworkId);
    Q_INVOKABLE void moveSelectedPage(int fromIndex, int toIndex);
    Q_INVOKABLE void setSelectedCoverPage(const QString& pageId);
    Q_INVOKABLE void removeSelectedPage(const QString& pageId);
    Q_INVOKABLE void deleteArtwork(const QString& artworkId);

    // Import & Drop & X/pixiv flows
    Q_INVOKABLE bool prepareImportFromUrls(const QList<QUrl>& urls);
    Q_INVOKABLE void clearPendingImport();
    Q_INVOKABLE void removePendingImportAt(int index);
    Q_INVOKABLE void movePendingImport(int index, int direction);
    Q_INVOKABLE QString pendingImportThumbUrl(const QString& path) const;

    Q_INVOKABLE void startXLinkDownload(const QString& inputText, bool quickAdd);
    Q_INVOKABLE void cancelXLinkDownload();
    Q_INVOKABLE void clearLinkDownloadError();

    // Suggestions
    Q_INVOKABLE QStringList suggestSingleValue(const QString& kind, const QString& query, const QString& currentValue) const;
    Q_INVOKABLE QStringList suggestTokenItems(const QString& kind, const QString& rawInput, const QStringList& exclude) const;
    Q_INVOKABLE QString extractActiveQuery(const QString& rawInput) const;
    Q_INVOKABLE QString stripActiveQuery(const QString& rawInput) const;

    // AI & Sync & System utilities
    Q_INVOKABLE void reindexAllArtworks();
    Q_INVOKABLE void downloadAiModels();
    Q_INVOKABLE void cancelAiModelDownload();

    Q_INVOKABLE void performLaunchSyncIfNeeded();
    Q_INVOKABLE void signInToGoogleDrive();
    Q_INVOKABLE void signOutFromGoogleDrive();
    Q_INVOKABLE void syncWithGoogleDrive(bool userInitiated = true);

    Q_INVOKABLE void copyToClipboard(const QString& text) const;
    Q_INVOKABLE QString clipboardText() const;
    Q_INVOKABLE bool clipboardHasSupportedUrl() const;
    Q_INVOKABLE void openExternalUrl(const QString& urlString) const;

    // Direct C++ accessors for tests
    const QVector<Artwork>& artworks() const { return m_artworks; }
    const LibraryStorage& storage() const { return m_storage; }

signals:
    void libraryChanged();
    void filteredChanged();
    void navigationChanged();
    void selectedArtworkChanged();
    void viewerSessionChanged();
    void uiSettingsChanged();
    void pendingImportChanged();
    void linkDownloadChanged();
    void queuedImportReady();
    void openImportDialogRequested();
    void openSyncDialogRequested();
    void linkQuickAddFinished();
    void indexingChanged();
    void aiModelChanged();
    void syncChanged();
    void errorMessageChanged();

private:
    LibraryStorage m_storage;
    GoogleAuthService m_authService;
    PixivAuthService m_pixivAuthService;
    OnnxVisualAnalyzer m_visualAnalyzer;
    SemanticSearchEngine m_searchEngine;
    ArtworkListModel m_filteredModel;

    QVector<Artwork> m_artworks;
    SyncState m_syncState;

    SidebarFilter m_selectedFilter;
    MediaKindFilter m_selectedMediaKindFilter = MediaKindFilter::All;
    QString m_searchText;
    SortOrder m_sortOrder = SortOrder::Newest;
    QString m_selectedArtworkId;
    QString m_similarityAnchorId;

    QVector<NavigationSnapshot> m_backStack;
    QVector<NavigationSnapshot> m_forwardStack;
    QMap<QString, double> m_savedGridOffsets;

    ViewerLayoutMode m_viewerLayoutMode = ViewerLayoutMode::SinglePage;
    int m_currentPageIndex = 0;
    double m_zoomScale = 1.0;
    bool m_inspectorVisible = true;
    bool m_fullScreenPresentation = false;

    QString m_themePreference = QStringLiteral("system");
    double m_thumbnailSize = 210.0;
    bool m_sidebarLibraryExpanded = true;
    bool m_sidebarKindExpanded = true;
    bool m_sidebarSeriesExpanded = true;
    bool m_sidebarCharactersExpanded = true;
    bool m_sidebarArtistsExpanded = true;
    bool m_sidebarTagsExpanded = true;

    QStringList m_pendingImportPaths;
    QString m_pendingImportTitle;
    QString m_pendingImportArtist;
    QString m_pendingImportWorkKind;
    QString m_pendingImportMediaKind;
    QStringList m_pendingImportTags;
    QString m_pendingImportSourceUrl;
    QString m_pendingImportSourceLabel;
    QString m_pendingImportNote;
    QString m_pendingStagingDirectory;

    bool m_isLinkDownloading = false;
    QString m_linkDownloadError;
    bool m_showPixivLoginHint = false;
    std::shared_ptr<std::atomic<bool>> m_linkCancelFlag;

    bool m_isIndexingInBackground = false;
    int m_indexingCompleted = 0;
    int m_indexingTotal = 0;
    std::shared_ptr<std::atomic<bool>> m_indexCancelFlag;

    bool m_isDownloadingAiModel = false;
    double m_aiModelDownloadProgress = 0.0;
    QString m_aiModelDownloadMessage;
    std::shared_ptr<std::atomic<bool>> m_modelDownloadCancelFlag;

    QString m_syncStatusKind = QStringLiteral("idle");
    QString m_syncStatusMessage;
    bool m_hasPerformedLaunchSync = false;
    QTimer m_autoSyncTimer;
    QTimer m_searchDebounceTimer;
    QString m_lastErrorMessage;

    void loadLibrary();
    void saveLibrary(bool triggerAutoSync = true);
    void loadUiSettings();
    void saveUiSettings() const;
    void refreshFilteredResults();

    int findArtworkIndex(const QString& artworkId) const;
    QVector<CountedItem> countedStrings(const QVector<QStringList>& groups) const;
    QVector<CountedItem> allSeriesList() const;
    QVector<CountedItem> allCharactersList() const;
    QVector<CountedItem> allArtistsList() const;
    QVector<CountedItem> allTagsList() const;

    NavigationSnapshot currentSnapshot() const;
    void performNavigation(const std::function<void()>& mutate);
    void applySnapshot(const NavigationSnapshot& snap);
    bool isSnapshotValid(const NavigationSnapshot& snap) const;
    void resetViewerForNewArtwork();

    void scheduleAutoSyncIfNeeded();
    void scheduleMissingVisualAnalysis();
    void indexArtworkInBackground(const QString& artworkId);
    void runBatchIndexing(const QStringList& ids);

    static QStringList normalizeStringList(const QStringList& items);
    QString createArtworkInternal(
        const QStringList& imagePaths,
        const QString& title,
        const QString& artist,
        WorkKind workKind,
        ArtworkMediaKind mediaKind,
        const QString& sourceSeries,
        const QStringList& characters,
        const QStringList& tags,
        const QVector<SourceLink>& sourceLinks,
        const QString& note);
};

} // namespace folio
