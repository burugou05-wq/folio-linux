pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: root
    visible: true
    width: libraryStore.savedWindowWidth
    height: libraryStore.savedWindowHeight
    minimumWidth: 920
    minimumHeight: 600
    title: libraryStore.hasSelectedArtwork
        ? (libraryStore.selectedArtwork.displayTitle + " — Folio")
        : "Folio"
    color: FolioTheme.surface

    Material.theme: FolioTheme.darkMode ? Material.Dark : Material.Light
    Material.accent: FolioTheme.focusAccent

    property string appendTargetArtworkId: ""
    property bool filePickerAppendsToPending: false
    property bool windowStateRestored: false

    function isTextInputFocused(): bool {
        const item = root.activeFocusItem
        return !!item && item.cursorPosition !== undefined
    }

    function anyDialogOpen(): bool {
        return importDialog.visible || xLinkDialog.visible || googleSyncDialog.visible
            || helpDialog.visible || updateDialog.visible || aiSettingsDialog.visible
            || errorDialog.visible || batchEditDialog.visible
    }

    function openFilePicker(appendToPending: bool) {
        root.filePickerAppendsToPending = appendToPending
        filePickerDialog.open()
    }

    function openImportDialogIfNeeded() {
        if (!importDialog.visible) importDialog.open()
    }

    function focusSearch() {
        if (libraryStore.hasSelectedArtwork) {
            libraryStore.closeArtwork()
        }
        Qt.callLater(function() {
            searchField.forceActiveFocus()
            searchField.selectAll()
        })
    }

    function showToast(message: string, canUndoAction: bool) {
        toast.message = message
        toast.canUndoAction = canUndoAction
        toast.shown = true
        toastTimer.interval = canUndoAction ? 6000 : 3200
        toastTimer.restart()
    }

    onVisibilityChanged: function(v) {
        const isFull = (v === Window.FullScreen)
        if (libraryStore.hasSelectedArtwork && libraryStore.fullScreenPresentation !== isFull) {
            libraryStore.fullScreenPresentation = isFull
        }
    }

    onClosing: {
        if (root.visibility !== Window.FullScreen) {
            libraryStore.saveWindowState(root.x, root.y, root.width, root.height, root.visibility === Window.Maximized)
        }
        libraryStore.sidebarWidth = sidebarPane.width
    }

    Connections {
        target: libraryStore

        function onViewerSessionChanged() {
            if (libraryStore.fullScreenPresentation) {
                if (root.visibility !== Window.FullScreen) {
                    root.showFullScreen()
                }
            } else if (root.visibility === Window.FullScreen) {
                if (libraryStore.savedWindowMaximized) root.showMaximized()
                else root.showNormal()
            }
        }

        function onQueuedImportReady() {
            root.openImportDialogIfNeeded()
        }

        function onOpenImportDialogRequested() {
            root.openImportDialogIfNeeded()
        }

        function onOpenXLinkWithUrlRequested(url) {
            xLinkDialog.openWithUrl(url)
        }

        function onOpenSyncDialogRequested() {
            googleSyncDialog.open()
        }

        function onErrorMessageChanged() {
            if (libraryStore.lastErrorMessage.length > 0 && !errorDialog.visible) {
                errorDialog.open()
            }
        }

        function onToastRequested(message, canUndoAction) {
            root.showToast(message, canUndoAction)
        }

        function onNavigationChanged() {
            if (searchField.text !== libraryStore.searchText) {
                searchField.text = libraryStore.searchText
            }
        }
    }

    Connections {
        target: appUpdater
        function onDialogRequestedChanged() {
            if (appUpdater.updateDialogRequested) {
                appUpdater.updateDialogRequested = false
                updateDialog.open()
            }
        }
    }

    Component.onCompleted: {
        if (libraryStore.savedWindowX >= 0 && libraryStore.savedWindowY >= 0) {
            root.x = libraryStore.savedWindowX
            root.y = libraryStore.savedWindowY
        }
        if (libraryStore.savedWindowMaximized) {
            root.showMaximized()
        }
        root.windowStateRestored = true
        searchField.text = libraryStore.searchText
        // Errors raised before QML was loaded (e.g. library load failure)
        if (libraryStore.lastErrorMessage.length > 0) {
            errorDialog.open()
        }
        libraryStore.performLaunchSyncIfNeeded()
        appUpdater.performLaunchCheckIfNeeded()
        Qt.callLater(function() { galleryGrid.focusGrid() })
    }

    // Global Keyboard Shortcuts
    Shortcut {
        sequence: "Ctrl+I"
        onActivated: root.openFilePicker(false)
    }
    Shortcut {
        sequence: "Ctrl+Shift+L"
        onActivated: xLinkDialog.open()
    }
    Shortcut {
        sequences: [StandardKey.Find]
        onActivated: root.focusSearch()
    }
    Shortcut {
        sequences: ["Ctrl+R", "F5"]
        onActivated: libraryStore.syncWithGoogleDrive(true)
    }
    Shortcut {
        sequences: ["F1", "Ctrl+?", "Ctrl+Shift+/"]
        onActivated: helpDialog.open()
    }
    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: libraryStore.canUndo && !root.isTextInputFocused()
        onActivated: libraryStore.undo()
    }
    Shortcut {
        sequences: [StandardKey.Paste]
        enabled: !libraryStore.hasSelectedArtwork && !root.isTextInputFocused() && !root.anyDialogOpen()
        onActivated: {
            const result = libraryStore.importFromClipboard()
            if (result === "empty") {
                root.showToast("クリップボードに取り込める画像や URL がありません", false)
            }
        }
    }
    Shortcut {
        sequence: "Alt+Left"
        enabled: libraryStore.canGoBack
        onActivated: libraryStore.goBack()
    }
    Shortcut {
        sequence: "Alt+Right"
        enabled: libraryStore.canGoForward
        onActivated: libraryStore.goForward()
    }
    Shortcut {
        sequences: ["Ctrl++", "Ctrl+="]
        enabled: libraryStore.hasSelectedArtwork
        onActivated: detailView.zoomInCentered()
    }
    Shortcut {
        sequence: "Ctrl+-"
        enabled: libraryStore.hasSelectedArtwork
        onActivated: detailView.zoomOutCentered()
    }
    Shortcut {
        sequence: "Ctrl+0"
        enabled: libraryStore.hasSelectedArtwork
        onActivated: detailView.resetZoomCentered()
    }

    // Top Material 3 Toolbar (shown in Gallery view)
    header: Rectangle {
        id: topToolbar
        visible: !libraryStore.hasSelectedArtwork && !libraryStore.fullScreenPresentation
        height: visible ? 56 : 0
        color: FolioTheme.surfaceContainerLow

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: FolioTheme.outlineVariant
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            spacing: 10

            // Navigation back / forward + Title
            Row {
                spacing: 4
                FolioIconButton {
                    iconName: "arrow_back"
                    iconSize: 18
                    buttonSize: 30
                    enabled: libraryStore.canGoBack
                    toolTipText: "戻る (Alt+←)"
                    onClicked: libraryStore.goBack()
                }
                FolioIconButton {
                    iconName: "arrow_forward"
                    iconSize: 18
                    buttonSize: 30
                    enabled: libraryStore.canGoForward
                    toolTipText: "進む (Alt+→)"
                    onClicked: libraryStore.goForward()
                }
            }

            Column {
                spacing: 0
                Layout.maximumWidth: 220

                Text {
                    text: libraryStore.navigationTitle
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    color: FolioTheme.onSurface
                    elide: Text.ElideRight
                    width: Math.min(implicitWidth, 210)
                }
                Text {
                    text: (libraryStore.selectedFilterType === "trash" ? libraryStore.trashCount : libraryStore.filteredArtworkCount) + " 作品"
                        + (libraryStore.navigationSubtitle.length > 0 ? (" ・ " + libraryStore.navigationSubtitle) : "")
                    font.pixelSize: 11
                    color: FolioTheme.onSurfaceVariant
                    elide: Text.ElideRight
                    width: Math.min(implicitWidth, 210)
                }
            }

            // Media Kind Segmented Filter (All / Illustration / Manga)
            Rectangle {
                Layout.preferredHeight: 34
                Layout.preferredWidth: mediaSegRow.implicitWidth + 8
                radius: 8
                color: FolioTheme.surfaceContainer
                border.width: 1
                border.color: FolioTheme.outlineVariant

                Row {
                    id: mediaSegRow
                    anchors.centerIn: parent
                    spacing: 2

                    Repeater {
                        model: [
                            { k: "all", l: "すべて" },
                            { k: "illustration", l: "イラスト" },
                            { k: "manga", l: "漫画" }
                        ]
                        delegate: FolioPillButton {
                            id: segBtn
                            required property var modelData
                            buttonHeight: 26
                            cornerRadius: 6
                            sidePadding: 9
                            text: segBtn.modelData.l
                            active: libraryStore.selectedMediaKindFilter === segBtn.modelData.k
                            containerColor: "transparent"
                            borderColor: active ? FolioTheme.outlineVariant : "transparent"
                            onClicked: libraryStore.selectedMediaKindFilter = segBtn.modelData.k
                        }
                    }
                }
            }

            // Search Bar
            Rectangle {
                id: searchBox
                Layout.fillWidth: true
                Layout.minimumWidth: 180
                Layout.maximumWidth: 380
                Layout.preferredHeight: 34
                radius: 17
                color: FolioTheme.surfaceContainerLowest
                border.width: searchField.activeFocus ? 1.5 : 1
                border.color: searchField.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 8
                    spacing: 6

                    MaterialIcon {
                        iconName: "search"
                        iconSize: 16
                        color: FolioTheme.onSurfaceVariant
                    }

                    TextInput {
                        id: searchField
                        Layout.fillWidth: true
                        font.pixelSize: 13
                        color: FolioTheme.onSurface
                        selectByMouse: true
                        clip: true
                        activeFocusOnTab: true
                        Accessible.role: Accessible.EditableText
                        Accessible.name: "検索"

                        property int suggestionIndex: -1
                        readonly property var suggestions: activeFocus && text.trim().length > 0
                            ? libraryStore.suggestSearchTerms(text) : []

                        onTextEdited: {
                            suggestionIndex = -1
                            if (libraryStore.searchText !== text) {
                                libraryStore.searchText = text
                            }
                        }

                        function applySuggestion(value: string) {
                            text = value + " "
                            libraryStore.searchText = text
                            suggestionIndex = -1
                            cursorPosition = text.length
                        }

                        Keys.onDownPressed: function(event) {
                            if (suggestions.length > 0) {
                                suggestionIndex = (suggestionIndex + 1) % suggestions.length
                                event.accepted = true
                            } else {
                                galleryGrid.focusGrid()
                            }
                        }
                        Keys.onUpPressed: function(event) {
                            if (suggestions.length > 0) {
                                suggestionIndex = suggestionIndex <= 0 ? suggestions.length - 1 : suggestionIndex - 1
                                event.accepted = true
                            }
                        }
                        Keys.onTabPressed: function(event) {
                            if (suggestionIndex >= 0 && suggestionIndex < suggestions.length) {
                                applySuggestion(suggestions[suggestionIndex])
                                event.accepted = true
                            } else {
                                event.accepted = false
                            }
                        }
                        Keys.onReturnPressed: {
                            if (suggestionIndex >= 0 && suggestionIndex < suggestions.length) {
                                applySuggestion(suggestions[suggestionIndex])
                            } else {
                                galleryGrid.focusGrid()
                            }
                        }
                        Keys.onEscapePressed: {
                            if (suggestionIndex >= 0) {
                                suggestionIndex = -1
                            } else if (text.length > 0) {
                                libraryStore.searchText = ""
                            } else {
                                galleryGrid.focusGrid()
                            }
                        }

                        Text {
                            visible: searchField.text.length === 0
                            text: "検索（タイトル・作者・タグ・色名、tag: artist: も可）"
                            font.pixelSize: 12
                            color: FolioTheme.onSurfaceVariant
                            anchors.verticalCenter: parent.verticalCenter
                            elide: Text.ElideRight
                            width: parent.width
                        }
                    }

                    FolioIconButton {
                        visible: searchField.text.length > 0
                        iconName: "close"
                        iconSize: 14
                        buttonSize: 20
                        iconColor: FolioTheme.onSurfaceVariant
                        toolTipText: "検索をクリア (Esc)"
                        onClicked: libraryStore.searchText = ""
                    }
                }

                // Search suggestion dropdown
                Popup {
                    id: searchSuggestPopup
                    y: searchBox.height + 4
                    width: searchBox.width
                    padding: 4
                    visible: searchField.activeFocus && searchField.suggestions.length > 0
                    closePolicy: Popup.NoAutoClose
                    focus: false

                    background: Rectangle {
                        radius: 10
                        color: FolioTheme.surfaceContainerLowest
                        border.width: 1
                        border.color: FolioTheme.outlineVariant
                    }

                    contentItem: Column {
                        spacing: 2
                        Repeater {
                            model: searchField.suggestions
                            delegate: Rectangle {
                                id: sugItem
                                required property string modelData
                                required property int index
                                width: searchSuggestPopup.availableWidth
                                height: 28
                                radius: 6
                                color: sugItem.index === searchField.suggestionIndex
                                    ? FolioTheme.primaryContainer
                                    : (sugItemMa.containsMouse ? FolioTheme.hoverOverlay : "transparent")
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.leftMargin: 10
                                    anchors.right: parent.right
                                    anchors.rightMargin: 10
                                    text: sugItem.modelData
                                    font.pixelSize: 12
                                    color: FolioTheme.onSurface
                                    elide: Text.ElideRight
                                }
                                MouseArea {
                                    id: sugItemMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: searchField.applySuggestion(sugItem.modelData)
                                }
                            }
                        }
                    }
                }
            }

            // Right Toolbar Actions
            RowLayout {
                spacing: 6

                // Sort Menu Button
                FolioPillButton {
                    iconName: "sort"
                    enabled: !libraryStore.isSearchOrSimilarityActive
                    text: {
                        if (libraryStore.isSearchOrSimilarityActive) return "関連度順"
                        switch (libraryStore.sortOrder) {
                        case "oldest": return "古い順"
                        case "titleAscending": return "タイトル順"
                        case "artistAscending": return "作者順"
                        default: return "新しい順"
                        }
                    }
                    toolTipText: libraryStore.isSearchOrSimilarityActive
                        ? "検索・類似検索中は関連度順で表示されます"
                        : "並び順"
                    onClicked: sortMenu.popup(this, 0, height + 4)

                    Menu {
                        id: sortMenu
                        ActionGroup { id: sortGroup; exclusive: true }
                        Action {
                            text: "新しい順"
                            checkable: true
                            ActionGroup.group: sortGroup
                            checked: libraryStore.sortOrder === "newest"
                            onTriggered: libraryStore.sortOrder = "newest"
                        }
                        Action {
                            text: "古い順"
                            checkable: true
                            ActionGroup.group: sortGroup
                            checked: libraryStore.sortOrder === "oldest"
                            onTriggered: libraryStore.sortOrder = "oldest"
                        }
                        Action {
                            text: "タイトル順"
                            checkable: true
                            ActionGroup.group: sortGroup
                            checked: libraryStore.sortOrder === "titleAscending"
                            onTriggered: libraryStore.sortOrder = "titleAscending"
                        }
                        Action {
                            text: "作者順"
                            checkable: true
                            ActionGroup.group: sortGroup
                            checked: libraryStore.sortOrder === "artistAscending"
                            onTriggered: libraryStore.sortOrder = "artistAscending"
                        }
                    }
                }

                // Sync status pill
                FolioPillButton {
                    id: syncPill
                    text: libraryStore.isSyncing ? "同期中" : "同期"
                    iconName: libraryStore.isSyncing ? "sync"
                        : (libraryStore.authService.signedIn ? "cloud_done" : "cloud_queue")
                    spinIcon: libraryStore.isSyncing
                    iconTint: libraryStore.syncStatusKind === "error"
                        ? FolioTheme.danger
                        : (libraryStore.authService.signedIn ? FolioTheme.success : FolioTheme.onSurfaceVariant)
                    toolTipText: libraryStore.lastSyncedAtText.length > 0
                        ? ("最終同期: " + libraryStore.lastSyncedAtText + (libraryStore.syncStatusKind === "error" ? "（エラー）" : ""))
                        : "Google Drive 同期 (Ctrl+R)"
                    onClicked: googleSyncDialog.open()
                }

                // Link Import Button (X / pixiv)
                FolioPillButton {
                    text: "リンクから追加"
                    iconName: "link"
                    toolTipText: "X / pixiv URL から追加 (Ctrl+Shift+L)"
                    onClicked: xLinkDialog.open()
                }

                // Primary Add Files Button
                FolioPillButton {
                    text: "追加"
                    iconName: "add"
                    highlighted: true
                    toolTipText: "画像ファイルを追加 (Ctrl+I) / 貼り付け (Ctrl+V)"
                    onClicked: root.openFilePicker(false)
                }

                // Overflow / Settings Menu Button
                FolioIconButton {
                    id: moreBtn
                    iconName: "tune"
                    iconSize: 18
                    buttonSize: 34
                    cornerRadius: 8
                    iconColor: FolioTheme.onSurfaceVariant
                    toolTipText: "設定とその他"
                    onClicked: settingsMenu.popup(moreBtn, 0, moreBtn.height + 4)

                    // Small update dot if update available
                    Rectangle {
                        visible: appUpdater.hasAvailableUpdate
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 6
                        width: 7
                        height: 7
                        radius: 3.5
                        color: FolioTheme.focusAccent
                    }

                    Menu {
                        id: settingsMenu

                        Menu {
                            title: "外観テーマ"
                            ActionGroup { id: themeGroup; exclusive: true }
                            Action {
                                text: "システムに合わせる"
                                checkable: true
                                ActionGroup.group: themeGroup
                                checked: libraryStore.themePreference === "system"
                                onTriggered: libraryStore.themePreference = "system"
                            }
                            Action {
                                text: "ライトモード"
                                checkable: true
                                ActionGroup.group: themeGroup
                                checked: libraryStore.themePreference === "light"
                                onTriggered: libraryStore.themePreference = "light"
                            }
                            Action {
                                text: "ダークモード"
                                checkable: true
                                ActionGroup.group: themeGroup
                                checked: libraryStore.themePreference === "dark"
                                onTriggered: libraryStore.themePreference = "dark"
                            }
                        }
                        MenuSeparator {}
                        MenuItem {
                            text: "AI ビジュアル検索・モデル設定..."
                            onTriggered: aiSettingsDialog.open()
                        }
                        MenuItem {
                            text: "pixiv アカウント連携..."
                            onTriggered: pixivLoginDialog.open()
                        }
                        MenuItem {
                            text: "フォルダからまとめて追加..."
                            onTriggered: folderPickerDialog.open()
                        }
                        MenuItem {
                            text: "クリップボードから取り込む (Ctrl+V)"
                            onTriggered: {
                                if (libraryStore.importFromClipboard() === "empty") {
                                    root.showToast("クリップボードに取り込める画像や URL がありません", false)
                                }
                            }
                        }
                        MenuItem {
                            text: libraryStore.canUndo ? ("元に戻す: " + libraryStore.undoDescription + " (Ctrl+Z)") : "元に戻す (Ctrl+Z)"
                            enabled: libraryStore.canUndo
                            onTriggered: libraryStore.undo()
                        }
                        MenuItem {
                            text: "ゴミ箱を開く (" + libraryStore.trashCount + ")"
                            onTriggered: libraryStore.navigateToFilter("trash")
                        }
                        MenuSeparator {}
                        MenuItem {
                            text: "使い方とショートカット (F1)"
                            onTriggered: helpDialog.open()
                        }
                        MenuItem {
                            text: appUpdater.hasAvailableUpdate
                                ? ("アップデートあり (v" + appUpdater.availableVersion + ")")
                                : "アップデートを確認..."
                            onTriggered: {
                                appUpdater.checkForUpdates(true)
                                updateDialog.open()
                            }
                        }
                    }
                }
            }
        }
    }

    // Main Content Area
    Item {
        anchors.fill: parent

        SplitView {
            id: mainSplit
            anchors.fill: parent
            visible: !libraryStore.hasSelectedArtwork
            orientation: Qt.Horizontal

            handle: Rectangle {
                implicitWidth: 1
                color: FolioTheme.outlineVariant
            }

            SidebarPane {
                id: sidebarPane
                SplitView.preferredWidth: libraryStore.sidebarWidth
                SplitView.minimumWidth: 200
                SplitView.maximumWidth: 360
                onOpenSyncDialog: googleSyncDialog.open()
                onOpenHelpDialog: helpDialog.open()
                onWidthChanged: if (root.windowStateRestored && mainSplit.resizing) sidebarWidthSaveTimer.restart()
            }

            GalleryGridView {
                id: galleryGrid
                SplitView.fillWidth: true
                onOpenFilePickerRequested: root.openFilePicker(false)
                onOpenXLinkDialogRequested: xLinkDialog.open()
                onAddPagesRequested: function(artworkId) {
                    root.appendTargetArtworkId = artworkId
                    appendPagesDialog.open()
                }
                onBatchEditRequested: function(ids) {
                    batchEditDialog.openForIds(ids)
                }
            }
        }

        ArtworkDetailView {
            id: detailView
            anchors.fill: parent
            visible: libraryStore.hasSelectedArtwork
            onAddPagesRequested: function(artworkId) {
                root.appendTargetArtworkId = artworkId
                appendPagesDialog.open()
            }
        }

        // Toast notification with optional Undo
        Rectangle {
            id: toast
            property string message: ""
            property bool canUndoAction: false
            property bool shown: false

            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: shown ? (libraryStore.hasSelectedArtwork ? 56 : 52) : -height
            z: 100
            visible: opacity > 0
            opacity: shown ? 1 : 0
            width: Math.min(parent.width - 48, toastRow.implicitWidth + 32)
            height: 44
            radius: 22
            color: FolioTheme.darkMode ? "#E6E8EC" : "#2B2D33"

            Behavior on opacity { NumberAnimation { duration: 160 } }
            Behavior on anchors.bottomMargin { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

            HoverHandler {
                id: toastHover
                onHoveredChanged: if (hovered) toastTimer.stop(); else toastTimer.restart()
            }

            RowLayout {
                id: toastRow
                anchors.fill: parent
                anchors.leftMargin: 18
                anchors.rightMargin: 8
                spacing: 10

                Text {
                    text: toast.message
                    font.pixelSize: 13
                    color: FolioTheme.darkMode ? "#1A1C20" : "#FFFFFF"
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                Button {
                    visible: toast.canUndoAction && libraryStore.canUndo
                    text: "元に戻す"
                    flat: true
                    font.pixelSize: 12
                    palette.buttonText: FolioTheme.darkMode ? "#1A73E8" : "#8AB4F8"
                    Material.foreground: FolioTheme.darkMode ? "#1A73E8" : "#8AB4F8"
                    onClicked: {
                        toast.shown = false
                        libraryStore.undo()
                    }
                }

                FolioIconButton {
                    iconName: "close"
                    iconSize: 14
                    buttonSize: 26
                    iconColor: FolioTheme.darkMode ? "#1A1C20" : "#FFFFFF"
                    toolTipText: "閉じる"
                    onClicked: toast.shown = false
                }
            }

            Timer {
                id: toastTimer
                interval: 3200
                onTriggered: toast.shown = false
            }
        }
    }

    Timer {
        id: sidebarWidthSaveTimer
        interval: 400
        onTriggered: libraryStore.sidebarWidth = sidebarPane.width
    }

    // Native File / Folder Pickers
    FileDialog {
        id: filePickerDialog
        title: root.filePickerAppendsToPending ? "追加する画像を選択" : "取り込む画像を選択"
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            "画像ファイル (*.png *.jpg *.jpeg *.webp *.gif *.bmp *.heic *.heif *.avif *.tiff *.tif)",
            "すべてのファイル (*)"
        ]
        onAccepted: {
            if (selectedFiles.length === 0) return
            if (root.filePickerAppendsToPending && libraryStore.pendingImportPaths.length > 0) {
                if (!libraryStore.appendPendingImportFromUrls(selectedFiles)) {
                    root.showToast("追加できる新しい画像がありませんでした", false)
                }
            } else if (!libraryStore.prepareImportFromUrls(selectedFiles)) {
                root.showToast("対応している画像ファイルがありません", false)
            }
            root.filePickerAppendsToPending = false
        }
        onRejected: root.filePickerAppendsToPending = false
    }

    FolderDialog {
        id: folderPickerDialog
        title: "取り込むフォルダを選択"
        onAccepted: {
            if (!libraryStore.prepareImportFromUrls([selectedFolder])) {
                root.showToast("フォルダ内に対応している画像がありません", false)
            }
        }
    }

    FileDialog {
        id: appendPagesDialog
        title: "追加するページ画像を選択"
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            "画像ファイル (*.png *.jpg *.jpeg *.webp *.gif *.bmp *.heic *.heif *.avif *.tiff *.tif)",
            "すべてのファイル (*)"
        ]
        onAccepted: {
            if (selectedFiles.length > 0 && root.appendTargetArtworkId.length > 0) {
                libraryStore.appendPagesFromUrls(selectedFiles, root.appendTargetArtworkId)
            }
            root.appendTargetArtworkId = ""
        }
        onRejected: root.appendTargetArtworkId = ""
    }

    // Dialogs
    ImportArtworkDialog {
        id: importDialog
        onAddMoreFilesRequested: root.openFilePicker(true)
    }

    XLinkImportDialog {
        id: xLinkDialog
        onOpenPixivLoginRequested: pixivLoginDialog.open()
    }

    PixivLoginDialog {
        id: pixivLoginDialog
        transientParent: root
    }

    GoogleSyncDialog {
        id: googleSyncDialog
    }

    HelpDialog {
        id: helpDialog
    }

    UpdateDialog {
        id: updateDialog
    }

    BatchEditDialog {
        id: batchEditDialog
    }

    // AI Visual Search & ONNX CLIP Model Dialog
    Dialog {
        id: aiSettingsDialog
        title: "AI ビジュアル検索設定"
        header: null
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(parent ? parent.width - 48 : 500, 500)
        padding: 20

        background: Rectangle {
            radius: 16
            color: FolioTheme.surfaceContainerLow
            border.width: 1
            border.color: FolioTheme.outlineVariant
        }

        contentItem: ColumnLayout {
            spacing: 12

            Text {
                text: "AI ビジュアル検索とオンデバイス CLIP モデル"
                font.pixelSize: 15
                font.weight: Font.DemiBold
                color: FolioTheme.onSurface
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: aiCol.implicitHeight + 20
                radius: 10
                color: FolioTheme.surfaceContainerLowest
                border.width: 1
                border.color: FolioTheme.outlineVariant

                ColumnLayout {
                    id: aiCol
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 6

                    Text {
                        text: "ONNX Runtime: " + (libraryStore.onnxRuntimeAvailable ? "利用可能" : "未検出（カラー解析のみ動作）")
                        font.pixelSize: 12
                        color: libraryStore.onnxRuntimeAvailable ? FolioTheme.success : FolioTheme.warning
                    }
                    Text {
                        text: "日本語 CLIP モデル: " + (libraryStore.aiModelReady ? "導入済み（オフライン推論可能）" : "未導入")
                        font.pixelSize: 12
                        color: libraryStore.aiModelReady ? FolioTheme.success : FolioTheme.onSurfaceVariant
                    }
                    Text {
                        visible: libraryStore.aiModelDownloadMessage.length > 0
                        text: libraryStore.aiModelDownloadMessage
                        font.pixelSize: 11
                        color: FolioTheme.onSurfaceVariant
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    ProgressBar {
                        visible: libraryStore.isDownloadingAiModel
                        Layout.fillWidth: true
                        value: libraryStore.aiModelDownloadProgress
                    }
                }
            }

            Text {
                text: libraryStore.aiModelLicenseSummary
                font.pixelSize: 11
                color: FolioTheme.onSurfaceVariant
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Button {
                    text: libraryStore.isDownloadingAiModel
                        ? "中止"
                        : (libraryStore.aiModelReady ? "モデルを検証" : "CLIP モデルを導入")
                    onClicked: {
                        if (libraryStore.isDownloadingAiModel) {
                            libraryStore.cancelAiModelDownload()
                        } else {
                            libraryStore.downloadAiModels()
                        }
                    }
                }

                Button {
                    text: "全作品を再解析"
                    enabled: !libraryStore.isIndexingInBackground
                    onClicked: libraryStore.reindexAllArtworks()
                }

                Item { Layout.fillWidth: true }

                Button {
                    text: "閉じる"
                    onClicked: aiSettingsDialog.accept()
                }
            }
        }
    }

    // Error Alert Dialog
    Dialog {
        id: errorDialog
        title: "お知らせ"
        header: null
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(parent ? parent.width - 48 : 420, 420)
        padding: 20

        // Always clear the message however the dialog is dismissed (OK / Esc / outside click)
        onClosed: libraryStore.lastErrorMessage = ""

        background: Rectangle {
            radius: 16
            color: FolioTheme.surfaceContainerLow
            border.width: 1
            border.color: FolioTheme.outlineVariant
        }

        contentItem: ColumnLayout {
            spacing: 14
            Text {
                text: "処理中にエラーが発生しました"
                font.pixelSize: 14
                font.weight: Font.DemiBold
                color: FolioTheme.onSurface
            }
            Text {
                text: libraryStore.lastErrorMessage
                font.pixelSize: 12
                color: FolioTheme.onSurfaceVariant
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button {
                    text: "OK"
                    onClicked: errorDialog.accept()
                }
            }
        }
    }
}
