import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: root
    visible: true
    width: 1320
    height: 840
    minimumWidth: 920
    minimumHeight: 600
    title: libraryStore.hasSelectedArtwork
        ? (libraryStore.selectedArtwork.displayTitle + " — Folio")
        : "Folio"
    color: FolioTheme.surface

    Material.theme: FolioTheme.darkMode ? Material.Dark : Material.Light
    Material.accent: FolioTheme.focusAccent

    property string appendTargetArtworkId: ""

    onVisibilityChanged: function(v) {
        var isFull = (v === Window.FullScreen)
        if (libraryStore.hasSelectedArtwork && libraryStore.fullScreenPresentation !== isFull) {
            libraryStore.fullScreenPresentation = isFull
        }
    }

    Connections {
        target: libraryStore

        function onViewerSessionChanged() {
            if (libraryStore.fullScreenPresentation) {
                if (root.visibility !== Window.FullScreen) {
                    root.showFullScreen()
                }
            } else if (root.visibility === Window.FullScreen) {
                root.showNormal()
            }
        }

        function onQueuedImportReady() {
            importDialog.open()
        }

        function onOpenImportDialogRequested() {
            filePickerDialog.open()
        }

        function onOpenSyncDialogRequested() {
            googleSyncDialog.open()
        }

        function onErrorMessageChanged() {
            if (libraryStore.lastErrorMessage.length > 0) {
                errorDialog.open()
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
        libraryStore.performLaunchSyncIfNeeded()
        appUpdater.performLaunchCheckIfNeeded()
    }

    // Global Keyboard Shortcuts
    Shortcut {
        sequence: "Ctrl+I"
        onActivated: filePickerDialog.open()
    }
    Shortcut {
        sequence: "Ctrl+Shift+L"
        onActivated: xLinkDialog.open()
    }
    Shortcut {
        sequence: "Ctrl+F"
        enabled: !libraryStore.hasSelectedArtwork
        onActivated: searchField.forceActiveFocus()
    }
    Shortcut {
        sequence: "Ctrl+R"
        onActivated: libraryStore.syncWithGoogleDrive(true)
    }
    Shortcut {
        sequence: "F5"
        onActivated: libraryStore.syncWithGoogleDrive(true)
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
        sequence: "F"
        enabled: libraryStore.hasSelectedArtwork
        onActivated: libraryStore.fullScreenPresentation = !libraryStore.fullScreenPresentation
    }
    Shortcut {
        sequence: "Ctrl++"
        enabled: libraryStore.hasSelectedArtwork
        onActivated: libraryStore.zoomIn()
    }
    Shortcut {
        sequence: "Ctrl+="
        enabled: libraryStore.hasSelectedArtwork
        onActivated: libraryStore.zoomIn()
    }
    Shortcut {
        sequence: "Ctrl+-"
        enabled: libraryStore.hasSelectedArtwork
        onActivated: libraryStore.zoomOut()
    }
    Shortcut {
        sequence: "Ctrl+0"
        enabled: libraryStore.hasSelectedArtwork
        onActivated: libraryStore.resetZoom()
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
                Rectangle {
                    width: 30
                    height: 30
                    radius: 15
                    opacity: libraryStore.canGoBack ? 1.0 : 0.35
                    color: backHistMa.containsMouse && libraryStore.canGoBack ? FolioTheme.hoverOverlay : "transparent"
                    MaterialIcon {
                        anchors.centerIn: parent
                        iconName: "arrow_back"
                        iconSize: 18
                        color: FolioTheme.onSurface
                    }
                    MouseArea {
                        id: backHistMa
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: libraryStore.canGoBack
                        cursorShape: Qt.PointingHandCursor
                        onClicked: libraryStore.goBack()
                    }
                    ToolTip.visible: backHistMa.containsMouse
                    ToolTip.text: "戻る (Alt+←)"
                }

                Rectangle {
                    width: 30
                    height: 30
                    radius: 15
                    opacity: libraryStore.canGoForward ? 1.0 : 0.35
                    color: fwdHistMa.containsMouse && libraryStore.canGoForward ? FolioTheme.hoverOverlay : "transparent"
                    MaterialIcon {
                        anchors.centerIn: parent
                        iconName: "arrow_forward"
                        iconSize: 18
                        color: FolioTheme.onSurface
                    }
                    MouseArea {
                        id: fwdHistMa
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: libraryStore.canGoForward
                        cursorShape: Qt.PointingHandCursor
                        onClicked: libraryStore.goForward()
                    }
                    ToolTip.visible: fwdHistMa.containsMouse
                    ToolTip.text: "進む (Alt+→)"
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
                    text: libraryStore.filteredArtworkCount + " 作品"
                        + (libraryStore.navigationSubtitle.length > 0 ? (" ・ " + libraryStore.navigationSubtitle) : "")
                    font.pixelSize: 11
                    color: FolioTheme.onSurfaceVariant
                    elide: Text.ElideRight
                    width: Math.min(implicitWidth, 210)
                }
            }

            // Media Kind Segmented Filter (All / Illustration / Manga)
            Rectangle {
                height: 34
                width: mediaSegRow.implicitWidth + 8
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
                        delegate: Rectangle {
                            required property var modelData
                            height: 26
                            width: segTxt.implicitWidth + 18
                            radius: 6
                            readonly property bool active: libraryStore.selectedMediaKindFilter === modelData.k
                            color: active ? FolioTheme.surfaceContainerLowest : (segMa.containsMouse ? FolioTheme.hoverOverlay : "transparent")
                            border.width: active ? 1 : 0
                            border.color: FolioTheme.outlineVariant

                            Text {
                                id: segTxt
                                anchors.centerIn: parent
                                text: modelData.l
                                font.pixelSize: 12
                                font.weight: active ? Font.Medium : Font.Normal
                                color: active ? FolioTheme.onSurface : FolioTheme.onSurfaceVariant
                            }

                            MouseArea {
                                id: segMa
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: libraryStore.selectedMediaKindFilter = modelData.k
                            }
                        }
                    }
                }
            }

            // Search Bar
            Rectangle {
                Layout.fillWidth: true
                Layout.minimumWidth: 180
                Layout.maximumWidth: 380
                height: 34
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
                        text: libraryStore.searchText
                        onTextChanged: {
                            if (libraryStore.searchText !== text) {
                                libraryStore.searchText = text
                            }
                        }

                        Text {
                            visible: searchField.text.length === 0
                            text: "検索（タイトル・作者・タグ・色名...）"
                            font.pixelSize: 12
                            color: FolioTheme.onSurfaceVariant
                            anchors.verticalCenter: parent.verticalCenter
                            elide: Text.ElideRight
                            width: parent.width
                        }
                    }

                    Rectangle {
                        visible: searchField.text.length > 0
                        width: 20
                        height: 20
                        radius: 10
                        color: clearSearchMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                        MaterialIcon {
                            anchors.centerIn: parent
                            iconName: "close"
                            iconSize: 14
                            color: FolioTheme.onSurfaceVariant
                        }
                        MouseArea {
                            id: clearSearchMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                searchField.text = ""
                                libraryStore.searchText = ""
                            }
                        }
                    }
                }
            }

            // Right Toolbar Actions
            RowLayout {
                spacing: 6

                // Sort Menu Button
                Rectangle {
                    height: 34
                    width: sortBtnRow.implicitWidth + 16
                    radius: 8
                    color: sortBtnMa.containsMouse ? FolioTheme.surfaceContainerHigh : FolioTheme.surfaceContainer
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    Row {
                        id: sortBtnRow
                        anchors.centerIn: parent
                        spacing: 4
                        MaterialIcon {
                            iconName: "sort"
                            iconSize: 16
                            color: FolioTheme.onSurfaceVariant
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            text: {
                                switch (libraryStore.sortOrder) {
                                case "oldest": return "古い順"
                                case "titleAscending": return "タイトル順"
                                case "artistAscending": return "作者順"
                                default: return "新しい順"
                                }
                            }
                            font.pixelSize: 12
                            color: FolioTheme.onSurface
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    MouseArea {
                        id: sortBtnMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: sortMenu.open()
                    }

                    Menu {
                        id: sortMenu
                        y: parent.height + 4
                        MenuItem {
                            text: "新しい順"
                            checkable: true
                            checked: libraryStore.sortOrder === "newest"
                            onTriggered: libraryStore.sortOrder = "newest"
                        }
                        MenuItem {
                            text: "古い順"
                            checkable: true
                            checked: libraryStore.sortOrder === "oldest"
                            onTriggered: libraryStore.sortOrder = "oldest"
                        }
                        MenuItem {
                            text: "タイトル順"
                            checkable: true
                            checked: libraryStore.sortOrder === "titleAscending"
                            onTriggered: libraryStore.sortOrder = "titleAscending"
                        }
                        MenuItem {
                            text: "作者順"
                            checkable: true
                            checked: libraryStore.sortOrder === "artistAscending"
                            onTriggered: libraryStore.sortOrder = "artistAscending"
                        }
                    }
                }

                // Sync status pill
                Rectangle {
                    height: 34
                    width: syncBtnRow.implicitWidth + 16
                    radius: 8
                    color: syncTopMa.containsMouse ? FolioTheme.surfaceContainerHigh : FolioTheme.surfaceContainer
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    Row {
                        id: syncBtnRow
                        anchors.centerIn: parent
                        spacing: 5
                        MaterialIcon {
                            iconName: libraryStore.isSyncing ? "sync"
                                : (libraryStore.authService.signedIn ? "cloud_done" : "cloud_queue")
                            iconSize: 16
                            color: libraryStore.syncStatusKind === "error"
                                ? FolioTheme.danger
                                : (libraryStore.authService.signedIn ? FolioTheme.success : FolioTheme.onSurfaceVariant)
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            text: libraryStore.isSyncing ? "同期中" : "同期"
                            font.pixelSize: 12
                            color: FolioTheme.onSurface
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    MouseArea {
                        id: syncTopMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: googleSyncDialog.open()
                    }
                }

                // Link Import Button (X / pixiv)
                Rectangle {
                    height: 34
                    width: linkBtnRow.implicitWidth + 18
                    radius: 8
                    color: linkTopMa.containsMouse ? FolioTheme.surfaceContainerHigh : FolioTheme.surfaceContainer
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    Row {
                        id: linkBtnRow
                        anchors.centerIn: parent
                        spacing: 5
                        MaterialIcon {
                            iconName: "link"
                            iconSize: 16
                            color: FolioTheme.onSurface
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            text: "リンクから追加"
                            font.pixelSize: 12
                            color: FolioTheme.onSurface
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    MouseArea {
                        id: linkTopMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: xLinkDialog.open()
                    }
                    ToolTip.visible: linkTopMa.containsMouse
                    ToolTip.text: "X / pixiv URL から追加 (Ctrl+Shift+L)"
                }

                // Primary Add Files Button
                Rectangle {
                    height: 34
                    width: addBtnRow.implicitWidth + 18
                    radius: 8
                    color: addTopMa.containsMouse ? Qt.darker(FolioTheme.primary, FolioTheme.darkMode ? 0.92 : 1.08) : FolioTheme.primary

                    Row {
                        id: addBtnRow
                        anchors.centerIn: parent
                        spacing: 5
                        MaterialIcon {
                            iconName: "add"
                            iconSize: 16
                            color: FolioTheme.onPrimary
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            text: "追加"
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: FolioTheme.onPrimary
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    MouseArea {
                        id: addTopMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: filePickerDialog.open()
                    }
                    ToolTip.visible: addTopMa.containsMouse
                    ToolTip.text: "画像ファイルを追加 (Ctrl+I)"
                }

                // Overflow / Settings Menu Button
                Rectangle {
                    width: 34
                    height: 34
                    radius: 8
                    color: moreMa.containsMouse ? FolioTheme.surfaceContainerHigh : "transparent"

                    MaterialIcon {
                        anchors.centerIn: parent
                        iconName: "tune"
                        iconSize: 18
                        color: FolioTheme.onSurfaceVariant
                    }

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

                    MouseArea {
                        id: moreMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: settingsMenu.open()
                    }

                    Menu {
                        id: settingsMenu
                        y: parent.height + 4

                        Menu {
                            title: "外観テーマ"
                            MenuItem {
                                text: "システムに合わせる"
                                checkable: true
                                checked: libraryStore.themePreference === "system"
                                onTriggered: libraryStore.themePreference = "system"
                            }
                            MenuItem {
                                text: "ライトモード"
                                checkable: true
                                checked: libraryStore.themePreference === "light"
                                onTriggered: libraryStore.themePreference = "light"
                            }
                            MenuItem {
                                text: "ダークモード"
                                checkable: true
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
                        MenuSeparator {}
                        MenuItem {
                            text: "使い方とショートカット"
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
            anchors.fill: parent
            visible: !libraryStore.hasSelectedArtwork
            orientation: Qt.Horizontal

            handle: Rectangle {
                implicitWidth: 1
                color: FolioTheme.outlineVariant
            }

            SidebarPane {
                id: sidebarPane
                SplitView.preferredWidth: 244
                SplitView.minimumWidth: 200
                SplitView.maximumWidth: 330
                onOpenSyncDialog: googleSyncDialog.open()
                onOpenHelpDialog: helpDialog.open()
            }

            GalleryGridView {
                id: galleryGrid
                SplitView.fillWidth: true
                onOpenFilePickerRequested: filePickerDialog.open()
                onOpenXLinkDialogRequested: xLinkDialog.open()
                onAddPagesRequested: function(artworkId) {
                    root.appendTargetArtworkId = artworkId
                    appendPagesDialog.open()
                }
            }
        }

        ArtworkDetailView {
            anchors.fill: parent
            visible: libraryStore.hasSelectedArtwork
            onAddPagesRequested: function(artworkId) {
                root.appendTargetArtworkId = artworkId
                appendPagesDialog.open()
            }
        }

        // Subtle indexing progress pill bottom-right
        Rectangle {
            visible: libraryStore.isIndexingInBackground && !libraryStore.fullScreenPresentation
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 14
            height: 30
            width: idxRow.implicitWidth + 20
            radius: 15
            color: FolioTheme.surfaceContainerLow
            border.width: 1
            border.color: FolioTheme.outlineVariant

            Row {
                id: idxRow
                anchors.centerIn: parent
                spacing: 6
                BusyIndicator {
                    running: true
                    implicitWidth: 14
                    implicitHeight: 14
                    anchors.verticalCenter: parent.verticalCenter
                }
                Text {
                    text: "ビジュアル解析中 (" + libraryStore.indexingCompleted + "/" + libraryStore.indexingTotal + ")"
                    font.pixelSize: 11
                    color: FolioTheme.onSurfaceVariant
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
    }

    // Native File / Folder Pickers
    FileDialog {
        id: filePickerDialog
        title: "取り込む画像を選択"
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            "画像ファイル (*.png *.jpg *.jpeg *.webp *.gif *.bmp *.heic *.heif *.avif *.tiff *.tif)",
            "すべてのファイル (*)"
        ]
        onAccepted: {
            if (selectedFiles.length > 0) {
                libraryStore.prepareImportFromUrls(selectedFiles)
                importDialog.open()
            }
        }
    }

    FolderDialog {
        id: folderPickerDialog
        title: "取り込むフォルダを選択"
        onAccepted: {
            libraryStore.prepareImportFromUrls([selectedFolder])
            importDialog.open()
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
    }

    // Dialogs
    ImportArtworkDialog {
        id: importDialog
        onAddMoreFilesRequested: filePickerDialog.open()
    }

    XLinkImportDialog {
        id: xLinkDialog
        onOpenPixivLoginRequested: pixivLoginDialog.open()
    }

    PixivLoginDialog {
        id: pixivLoginDialog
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

    // AI Visual Search & ONNX CLIP Model Dialog
    Dialog {
        id: aiSettingsDialog
        title: "AI ビジュアル検索設定"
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
                implicitHeight: aiCol.implicitHeight + 20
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
                    text: libraryStore.isDownloadingAiModel ? "ダウンロード中止" : (libraryStore.aiModelReady ? "モデルを再確認" : "CLIP モデルを導入")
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
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(parent ? parent.width - 48 : 420, 420)
        padding: 20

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
                    onClicked: {
                        libraryStore.lastErrorMessage = ""
                        errorDialog.accept()
                    }
                }
            }
        }
    }
}
