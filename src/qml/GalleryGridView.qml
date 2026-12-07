pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    signal openFilePickerRequested()
    signal openXLinkDialogRequested()
    signal addPagesRequested(string artworkId)
    signal batchEditRequested(var artworkIds)

    property bool isDropTargeted: false
    property var deleteConfirmIds: []
    property string deleteConfirmTitle: ""

    // Multi-selection state (id -> true)
    property var selectedIdMap: ({})
    property int selectionCount: 0
    property int selectionAnchorIndex: -1

    readonly property bool isTrashView: libraryStore.selectedFilterType === "trash"
    readonly property bool showMatchReason: libraryStore.isSearchOrSimilarityActive

    function focusGrid() {
        if (root.isTrashView) trashGrid.forceActiveFocus()
        else gridView.forceActiveFocus()
    }

    function selectedIds(): var {
        return Object.keys(root.selectedIdMap)
    }

    function isSelected(artworkId: string): bool {
        return root.selectedIdMap[artworkId] === true
    }

    function setSelection(ids: var) {
        const next = {}
        for (let i = 0; i < ids.length; ++i) next[ids[i]] = true
        root.selectedIdMap = next
        root.selectionCount = ids.length
    }

    function clearSelection() {
        root.selectedIdMap = ({})
        root.selectionCount = 0
        root.selectionAnchorIndex = -1
    }

    function toggleSelection(artworkId: string, rowIndex: int) {
        const next = Object.assign({}, root.selectedIdMap)
        if (next[artworkId]) delete next[artworkId]
        else next[artworkId] = true
        root.selectedIdMap = next
        root.selectionCount = Object.keys(next).length
        root.selectionAnchorIndex = rowIndex
    }

    function selectRangeTo(rowIndex: int) {
        const anchor = root.selectionAnchorIndex >= 0 ? root.selectionAnchorIndex : rowIndex
        const ids = libraryStore.filteredModel.artworkIdsInRange(anchor, rowIndex)
        const next = Object.assign({}, root.selectedIdMap)
        for (let i = 0; i < ids.length; ++i) next[ids[i]] = true
        root.selectedIdMap = next
        root.selectionCount = Object.keys(next).length
    }

    function pruneSelection() {
        if (root.selectionCount === 0) return
        const next = {}
        let count = 0
        const keys = Object.keys(root.selectedIdMap)
        for (let i = 0; i < keys.length; ++i) {
            if (libraryStore.filteredModel.indexOfArtworkId(keys[i]) >= 0) {
                next[keys[i]] = true
                ++count
            }
        }
        root.selectedIdMap = next
        root.selectionCount = count
    }

    function requestDelete(ids: var, title: string) {
        if (!ids || ids.length === 0) return
        root.deleteConfirmIds = ids.slice()
        root.deleteConfirmTitle = title
        deleteGridConfirmDialog.open()
    }

    function deleteCurrentOrSelection() {
        if (root.selectionCount > 0) {
            requestDelete(selectedIds(), "")
        } else if (gridView.currentItem) {
            const item = gridView.currentItem
            requestDelete([item.artworkId], item.title)
        }
    }

    function handleEscape(): bool {
        if (root.selectionCount > 0) {
            clearSelection()
            return true
        }
        if (libraryStore.searchText.length > 0) {
            libraryStore.searchText = ""
            return true
        }
        if (libraryStore.similarityAnchorId.length > 0) {
            libraryStore.clearSimilaritySearch()
            return true
        }
        return false
    }

    function openPreviewForCurrent() {
        if (!gridView.currentItem) return
        quickPreview.artworkId = gridView.currentItem.artworkId
        quickPreview.artworkTitle = gridView.currentItem.title
        quickPreview.artworkArtist = gridView.currentItem.artist
        quickPreview.imageUrl = gridView.currentItem.coverImageUrl.replace("/thumb/520/", "/thumb/1600/")
        quickPreview.open()
    }

    function showContextMenu(artworkId: string, title: string, isFavorite: bool) {
        cardContextMenu.contextArtworkId = artworkId
        cardContextMenu.contextTitle = title
        cardContextMenu.contextIsFavorite = isFavorite
        cardContextMenu.useSelection = root.selectionCount > 1 && root.isSelected(artworkId)
        cardContextMenu.popup()
    }

    Connections {
        target: libraryStore

        function onFilterContextChanged() {
            root.clearSelection()
            const target = libraryStore.savedGridOffset(libraryStore.filterContextKey)
            gridView.suppressOffsetSave = true
            Qt.callLater(function() {
                gridView.restoreOffset(target)
                gridView.suppressOffsetSave = false
            })
        }

        function onFilteredChanged() {
            root.pruneSelection()
        }

        function onNavigationChanged() {
            if (!libraryStore.hasSelectedArtwork && gridView.wasShowingArtwork) {
                gridView.wasShowingArtwork = false
                const target = libraryStore.savedGridOffset(libraryStore.filterContextKey)
                const lastId = gridView.lastOpenedArtworkId
                gridView.suppressOffsetSave = true
                Qt.callLater(function() {
                    gridView.restoreOffset(target)
                    const row = libraryStore.filteredModel.indexOfArtworkId(lastId)
                    if (row >= 0) {
                        gridView.currentIndex = row
                        gridView.positionViewAtIndex(row, GridView.Contain)
                    }
                    gridView.suppressOffsetSave = false
                    root.focusGrid()
                })
            } else if (libraryStore.hasSelectedArtwork) {
                gridView.wasShowingArtwork = true
                gridView.lastOpenedArtworkId = libraryStore.selectedArtworkId
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Similarity search inline banner
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 44 : 0
            visible: libraryStore.similarityAnchorId.length > 0 && !root.isTrashView
            color: FolioTheme.surfaceContainerLow

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 10

                MaterialIcon {
                    iconName: "filter_none"
                    iconSize: 17
                    color: FolioTheme.onSurfaceVariant
                }

                Text {
                    text: "「" + libraryStore.similarityAnchorTitle + "」に視覚的に似ている作品を表示中"
                    font.pixelSize: 13
                    color: FolioTheme.onSurface
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                Button {
                    text: "解除 (Esc)"
                    Layout.preferredHeight: 30
                    onClicked: libraryStore.clearSimilaritySearch()
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: FolioTheme.outlineVariant
            }
        }

        // Subtle inline banner when local ONNX AI model isn't downloaded yet
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 40 : 0
            visible: !root.isTrashView && libraryStore.totalArtworkCount > 0 && !libraryStore.aiModelReady && libraryStore.onnxRuntimeAvailable
            color: FolioTheme.surfaceContainerLow

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 10

                MaterialIcon {
                    iconName: "manage_search"
                    iconSize: 16
                    color: FolioTheme.onSurfaceVariant
                }

                Text {
                    Layout.fillWidth: true
                    text: libraryStore.isDownloadingAiModel
                        ? libraryStore.aiModelDownloadMessage + " (" + Math.round(libraryStore.aiModelDownloadProgress * 100) + "%)"
                        : "日本語セマンティックAI検索モデル（約143 MB）が未導入です（現在は文字検索・色調検索が有効）"
                    font.pixelSize: 12
                    color: FolioTheme.onSurfaceVariant
                    elide: Text.ElideRight
                }

                ProgressBar {
                    visible: libraryStore.isDownloadingAiModel
                    value: libraryStore.aiModelDownloadProgress
                    Layout.preferredWidth: 110
                }

                Button {
                    visible: !libraryStore.isDownloadingAiModel
                    text: "モデルを取得"
                    Layout.preferredHeight: 30
                    onClicked: libraryStore.downloadAiModels()
                }

                Button {
                    visible: libraryStore.isDownloadingAiModel
                    text: "中止"
                    Layout.preferredHeight: 30
                    onClicked: libraryStore.cancelAiModelDownload()
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: FolioTheme.outlineVariant
            }
        }

        // Multi-selection action bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 46 : 0
            visible: root.selectionCount > 0 && !root.isTrashView
            color: FolioTheme.primaryContainer

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 6

                FolioIconButton {
                    iconName: "close"
                    iconSize: 18
                    buttonSize: 30
                    iconColor: FolioTheme.onPrimaryContainer
                    toolTipText: "選択を解除 (Esc)"
                    onClicked: root.clearSelection()
                }

                Text {
                    text: root.selectionCount + " 件を選択中"
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    color: FolioTheme.onPrimaryContainer
                    Layout.fillWidth: true
                }

                FolioPillButton {
                    text: "すべて選択"
                    buttonHeight: 30
                    onClicked: root.setSelection(libraryStore.filteredModel.allArtworkIds())
                }
                FolioPillButton {
                    text: "お気に入り"
                    iconName: "star"
                    buttonHeight: 30
                    onClicked: libraryStore.batchSetFavorite(root.selectedIds(), true)
                }
                FolioPillButton {
                    text: "解除"
                    buttonHeight: 30
                    toolTipText: "お気に入りから外す"
                    onClicked: libraryStore.batchSetFavorite(root.selectedIds(), false)
                }
                FolioPillButton {
                    text: "一括編集"
                    iconName: "edit"
                    buttonHeight: 30
                    onClicked: root.batchEditRequested(root.selectedIds())
                }
                FolioPillButton {
                    text: "削除"
                    iconName: "delete"
                    buttonHeight: 30
                    onClicked: root.requestDelete(root.selectedIds(), "")
                }
            }
        }

        // Main Gallery area
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Drop handling for the whole gallery (files, folders, X / pixiv URLs)
            DropArea {
                id: galleryDropArea
                anchors.fill: parent
                enabled: !root.isTrashView
                onEntered: function(drag) {
                    if (drag.hasUrls || drag.hasText) {
                        root.isDropTargeted = true
                        drag.acceptProposedAction()
                    } else {
                        drag.accepted = false
                    }
                }
                onExited: root.isDropTargeted = false
                onDropped: function(drop) {
                    root.isDropTargeted = false
                    const result = libraryStore.handleDroppedUrls(drop.hasUrls ? drop.urls : [], drop.hasText ? drop.text : "")
                    if (result === "unsupported") {
                        libraryStore.notifyToast("対応していないファイル形式です（画像・フォルダ・X / pixiv の URL に対応）", false)
                    } else {
                        drop.acceptProposedAction()
                    }
                }
            }

            // Empty Library
            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width - 64, 480)
                spacing: 14
                visible: !root.isTrashView && libraryStore.totalArtworkCount === 0

                MaterialIcon {
                    Layout.alignment: Qt.AlignHCenter
                    iconName: "photo_library"
                    iconSize: 44
                    color: FolioTheme.onSurfaceVariant
                }

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "作品がありません"
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                    color: FolioTheme.onSurface
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: "画像ファイルやフォルダ、X / pixiv の URL をここにドラッグ＆ドロップするか、ツールバーの「追加」・Ctrl+V の貼り付けで登録できます。"
                    font.pixelSize: 13
                    color: FolioTheme.onSurfaceVariant
                }

                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 10

                    Button {
                        text: "画像を追加"
                        highlighted: true
                        onClicked: root.openFilePickerRequested()
                    }

                    Button {
                        text: "X / pixiv リンクから追加"
                        onClicked: root.openXLinkDialogRequested()
                    }
                }
            }

            // Empty Search
            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width - 64, 440)
                spacing: 12
                visible: !root.isTrashView && libraryStore.totalArtworkCount > 0 && libraryStore.filteredArtworkCount === 0

                MaterialIcon {
                    Layout.alignment: Qt.AlignHCenter
                    iconName: "search"
                    iconSize: 40
                    color: FolioTheme.onSurfaceVariant
                }

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "一致する作品がありません"
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                    color: FolioTheme.onSurface
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: "検索条件や種別（すべて / イラスト / 漫画）・フィルタを変更してお試しください。"
                    font.pixelSize: 13
                    color: FolioTheme.onSurfaceVariant
                }

                Button {
                    Layout.alignment: Qt.AlignHCenter
                    visible: libraryStore.searchText.length > 0
                    text: "検索をクリア"
                    onClicked: libraryStore.searchText = ""
                }
            }

            // Grid View
            GridView {
                id: gridView
                anchors.fill: parent
                anchors.margins: 16
                visible: !root.isTrashView && libraryStore.filteredArtworkCount > 0
                clip: true
                focus: true
                keyNavigationEnabled: true
                currentIndex: -1
                highlightFollowsCurrentItem: false
                activeFocusOnTab: true
                Accessible.name: "作品ギャラリー"

                property bool suppressOffsetSave: false
                property bool wasShowingArtwork: false
                property string lastOpenedArtworkId: ""

                readonly property real desiredCardWidth: libraryStore.thumbnailSize
                readonly property int columnCount: Math.max(1, Math.floor((width + 16) / (desiredCardWidth + 16)))
                readonly property real actualCardWidth: Math.floor((width - (columnCount - 1) * 16) / columnCount)
                readonly property real thumbHeight: Math.round(actualCardWidth * 1.25) // 4:5 aspect ratio

                cellWidth: actualCardWidth + 16
                cellHeight: thumbHeight + 76

                model: libraryStore.filteredModel
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                function restoreOffset(target: real) {
                    const maxY = Math.max(0, contentHeight - height)
                    contentY = Math.max(0, Math.min(target, maxY)) + originY
                }

                onContentYChanged: {
                    if (!suppressOffsetSave && visible && !libraryStore.hasSelectedArtwork) {
                        libraryStore.saveGridOffset(libraryStore.filterContextKey, contentY - originY)
                    }
                }

                WheelHandler {
                    acceptedModifiers: Qt.ControlModifier
                    onWheel: function(event) {
                        const step = event.angleDelta.y > 0 ? 10 : -10
                        libraryStore.thumbnailSize = libraryStore.thumbnailSize + step
                        event.accepted = true
                    }
                }

                Keys.onReturnPressed: {
                    if (currentItem) libraryStore.openArtwork(currentItem.artworkId)
                }
                Keys.onEnterPressed: {
                    if (currentItem) libraryStore.openArtwork(currentItem.artworkId)
                }
                Keys.onSpacePressed: function(event) {
                    if (event.modifiers & Qt.ControlModifier) {
                        if (currentItem) root.toggleSelection(currentItem.artworkId, currentIndex)
                    } else {
                        root.openPreviewForCurrent()
                    }
                }
                Keys.onDeletePressed: root.deleteCurrentOrSelection()
                Keys.onEscapePressed: function(event) {
                    event.accepted = root.handleEscape()
                }
                Keys.onPressed: function(event) {
                    if (event.key === Qt.Key_A && (event.modifiers & Qt.ControlModifier)) {
                        root.setSelection(libraryStore.filteredModel.allArtworkIds())
                        event.accepted = true
                    } else if ((event.modifiers & Qt.ShiftModifier)
                               && (event.key === Qt.Key_Left || event.key === Qt.Key_Right
                                   || event.key === Qt.Key_Up || event.key === Qt.Key_Down)) {
                        if (root.selectionAnchorIndex < 0) root.selectionAnchorIndex = Math.max(0, currentIndex)
                        if (event.key === Qt.Key_Left) moveCurrentIndexLeft()
                        else if (event.key === Qt.Key_Right) moveCurrentIndexRight()
                        else if (event.key === Qt.Key_Up) moveCurrentIndexUp()
                        else moveCurrentIndexDown()
                        root.selectRangeTo(currentIndex)
                        event.accepted = true
                    } else if (currentIndex < 0 && count > 0
                               && (event.key === Qt.Key_Left || event.key === Qt.Key_Right
                                   || event.key === Qt.Key_Up || event.key === Qt.Key_Down)) {
                        currentIndex = indexAt(contentX + 1, contentY + 1) >= 0 ? indexAt(contentX + 1, contentY + 1) : 0
                        event.accepted = true
                    }
                }

                delegate: Item {
                    id: cardDelegate
                    required property int index
                    required property string artworkId
                    required property string title
                    required property string artist
                    required property string sourceSeries
                    required property string workKind
                    required property string mediaKind
                    required property int pageCount
                    required property bool isFavorite
                    required property string coverImageUrl
                    required property string matchReasonText

                    width: gridView.actualCardWidth
                    height: gridView.thumbHeight + 60

                    readonly property bool hovered: cardMa.containsMouse
                    readonly property bool selected: root.selectedIdMap[cardDelegate.artworkId] === true
                    readonly property bool isCurrent: gridView.activeFocus && gridView.currentIndex === cardDelegate.index
                    property bool pageDropTargeted: false

                    Accessible.role: Accessible.ListItem
                    Accessible.name: cardDelegate.title + "、" + cardDelegate.artist

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 7

                        Item {
                            Layout.fillWidth: true
                            Layout.preferredHeight: gridView.thumbHeight

                            // Subtle stacked sheet for multi-page artworks
                            Rectangle {
                                visible: cardDelegate.pageCount > 1
                                x: 4
                                y: -4
                                width: parent.width - 4
                                height: parent.height - 4
                                radius: FolioTheme.radiusMedium
                                color: FolioTheme.surfaceContainerHigh
                                border.width: 1
                                border.color: FolioTheme.outlineVariant
                            }

                            Rectangle {
                                id: thumbClip
                                anchors.fill: parent
                                radius: FolioTheme.radiusMedium
                                color: FolioTheme.surfaceContainer
                                clip: true

                                Image {
                                    id: coverImg
                                    anchors.fill: parent
                                    source: cardDelegate.coverImageUrl
                                    asynchronous: true
                                    fillMode: Image.PreserveAspectCrop
                                    cache: true
                                    sourceSize.width: 520
                                    sourceSize.height: 650

                                    MaterialIcon {
                                        anchors.centerIn: parent
                                        visible: coverImg.status !== Image.Ready
                                        iconName: "image"
                                        iconSize: 28
                                        color: FolioTheme.onSurfaceVariant
                                    }
                                }

                                // Selection tint
                                Rectangle {
                                    anchors.fill: parent
                                    visible: cardDelegate.selected || cardDelegate.pageDropTargeted
                                    color: Qt.rgba(FolioTheme.focusAccent.r, FolioTheme.focusAccent.g, FolioTheme.focusAccent.b, 0.18)
                                }

                                // Border + hover / focus / selected accent
                                Rectangle {
                                    anchors.fill: parent
                                    radius: FolioTheme.radiusMedium
                                    color: "transparent"
                                    border.width: (cardDelegate.selected || cardDelegate.isCurrent || cardDelegate.pageDropTargeted) ? 3
                                        : (cardDelegate.hovered ? 2 : 1)
                                    border.color: (cardDelegate.selected || cardDelegate.isCurrent || cardDelegate.hovered || cardDelegate.pageDropTargeted)
                                        ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                                }

                                // Selection check badge
                                Rectangle {
                                    visible: cardDelegate.selected
                                    anchors.bottom: parent.bottom
                                    anchors.right: parent.right
                                    anchors.margins: 8
                                    width: 24
                                    height: 24
                                    radius: 12
                                    color: FolioTheme.focusAccent
                                    MaterialIcon {
                                        anchors.centerIn: parent
                                        iconName: "check"
                                        iconSize: 16
                                        color: "#FFFFFF"
                                    }
                                }

                                // Drop-to-append hint
                                Rectangle {
                                    visible: cardDelegate.pageDropTargeted
                                    anchors.centerIn: parent
                                    width: dropAppendLbl.implicitWidth + 20
                                    height: 28
                                    radius: 14
                                    color: FolioTheme.surfaceContainerLowest
                                    Text {
                                        id: dropAppendLbl
                                        anchors.centerIn: parent
                                        text: "ページとして追加"
                                        font.pixelSize: 11
                                        font.weight: Font.Medium
                                        color: FolioTheme.onSurface
                                    }
                                }

                                // Top-left favorite badge (quiet surface pill)
                                Rectangle {
                                    visible: cardDelegate.isFavorite
                                    anchors.top: parent.top
                                    anchors.left: parent.left
                                    anchors.margins: 8
                                    width: 26
                                    height: 26
                                    radius: 13
                                    color: Qt.rgba(0.08, 0.08, 0.10, 0.68)

                                    MaterialIcon {
                                        anchors.centerIn: parent
                                        iconName: "star"
                                        iconSize: 14
                                        filled: true
                                        color: FolioTheme.favoriteStar
                                    }
                                }

                                // Top-right page count pill
                                Rectangle {
                                    visible: cardDelegate.pageCount > 1
                                    anchors.top: parent.top
                                    anchors.right: parent.right
                                    anchors.margins: 8
                                    height: 22
                                    width: pagePillRow.implicitWidth + 12
                                    radius: 11
                                    color: Qt.rgba(0.08, 0.08, 0.10, 0.68)

                                    Row {
                                        id: pagePillRow
                                        anchors.centerIn: parent
                                        spacing: 4
                                        MaterialIcon {
                                            iconName: "layers"
                                            iconSize: 12
                                            color: "#FFFFFF"
                                            anchors.verticalCenter: parent.verticalCenter
                                        }
                                        Text {
                                            text: cardDelegate.pageCount
                                            font.pixelSize: 11
                                            font.weight: Font.Medium
                                            font.features: ({ "tnum": 1 })
                                            color: "#FFFFFF"
                                            anchors.verticalCenter: parent.verticalCenter
                                        }
                                    }
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 2
                            Layout.rightMargin: 2
                            spacing: 2

                            Text {
                                Layout.fillWidth: true
                                text: cardDelegate.title
                                font.pixelSize: 13
                                font.weight: Font.Medium
                                color: FolioTheme.onSurface
                                elide: Text.ElideRight
                            }

                            Text {
                                Layout.fillWidth: true
                                text: cardDelegate.sourceSeries.length > 0
                                    ? (cardDelegate.artist + " / " + cardDelegate.sourceSeries)
                                    : cardDelegate.artist
                                font.pixelSize: 12
                                color: FolioTheme.onSurfaceVariant
                                elide: Text.ElideRight
                            }

                            Text {
                                Layout.fillWidth: true
                                visible: root.showMatchReason && cardDelegate.matchReasonText.length > 0
                                text: cardDelegate.matchReasonText
                                font.pixelSize: 11
                                color: FolioTheme.secondary
                                elide: Text.ElideRight
                            }
                        }
                    }

                    MouseArea {
                        id: cardMa
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        cursorShape: Qt.PointingHandCursor
                        onClicked: function(mouse) {
                            gridView.currentIndex = cardDelegate.index
                            gridView.forceActiveFocus()
                            if (mouse.button === Qt.RightButton) {
                                root.showContextMenu(cardDelegate.artworkId, cardDelegate.title, cardDelegate.isFavorite)
                            } else if (mouse.modifiers & Qt.ControlModifier) {
                                root.toggleSelection(cardDelegate.artworkId, cardDelegate.index)
                            } else if (mouse.modifiers & Qt.ShiftModifier) {
                                root.selectRangeTo(cardDelegate.index)
                            } else if (root.selectionCount > 0) {
                                root.toggleSelection(cardDelegate.artworkId, cardDelegate.index)
                            } else {
                                root.selectionAnchorIndex = cardDelegate.index
                                libraryStore.openArtwork(cardDelegate.artworkId)
                            }
                        }
                    }

                    // Drop local image files onto a card to append pages
                    DropArea {
                        anchors.fill: parent
                        onEntered: function(drag) {
                            let allLocal = drag.hasUrls && drag.urls.length > 0
                            if (allLocal) {
                                for (let i = 0; i < drag.urls.length; ++i) {
                                    if (String(drag.urls[i]).indexOf("file:") !== 0) {
                                        allLocal = false
                                        break
                                    }
                                }
                            }
                            if (allLocal) {
                                cardDelegate.pageDropTargeted = true
                                root.isDropTargeted = false
                                drag.acceptProposedAction()
                            } else {
                                drag.accepted = false
                            }
                        }
                        onExited: cardDelegate.pageDropTargeted = false
                        onDropped: function(drop) {
                            cardDelegate.pageDropTargeted = false
                            root.isDropTargeted = false
                            if (drop.hasUrls) {
                                libraryStore.appendPagesFromUrls(drop.urls, cardDelegate.artworkId)
                                drop.acceptProposedAction()
                            }
                        }
                    }
                }
            }

            // Trash View
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 12
                visible: root.isTrashView

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    MaterialIcon {
                        iconName: "delete"
                        iconSize: 20
                        color: FolioTheme.onSurfaceVariant
                    }
                    Text {
                        text: "ゴミ箱の作品は削除から30日後に完全に削除されます。"
                        font.pixelSize: 12
                        color: FolioTheme.onSurfaceVariant
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                    Button {
                        text: "ゴミ箱を空にする"
                        enabled: libraryStore.trashCount > 0
                        onClicked: emptyTrashConfirmDialog.open()
                    }
                }

                Text {
                    visible: libraryStore.trashCount === 0
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 60
                    text: "ゴミ箱は空です"
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    color: FolioTheme.onSurfaceVariant
                }

                GridView {
                    id: trashGrid
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: libraryStore.trashCount > 0
                    clip: true
                    model: libraryStore.trashedArtworks
                    readonly property int columnCount: Math.max(1, Math.floor((width + 16) / (180 + 16)))
                    readonly property real cardW: Math.floor((width - (columnCount - 1) * 16) / columnCount)
                    cellWidth: cardW + 16
                    cellHeight: cardW * 1.25 + 110
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Item {
                        id: trashCard
                        required property var modelData
                        width: trashGrid.cardW
                        height: trashGrid.cardW * 1.25 + 96

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 6

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: trashGrid.cardW * 1.25
                                radius: FolioTheme.radiusMedium
                                color: FolioTheme.surfaceContainer
                                border.width: 1
                                border.color: FolioTheme.outlineVariant
                                clip: true
                                Image {
                                    anchors.fill: parent
                                    source: trashCard.modelData.coverImageUrl
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                    sourceSize.width: 400
                                    opacity: 0.75
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                text: trashCard.modelData.title
                                font.pixelSize: 13
                                font.weight: Font.Medium
                                color: FolioTheme.onSurface
                                elide: Text.ElideRight
                            }
                            Text {
                                Layout.fillWidth: true
                                text: "残り " + trashCard.modelData.remainingDays + " 日・" + trashCard.modelData.deletedAtText
                                font.pixelSize: 11
                                color: FolioTheme.onSurfaceVariant
                                elide: Text.ElideRight
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                FolioPillButton {
                                    Layout.fillWidth: true
                                    text: "復元"
                                    iconName: "restore_from_trash"
                                    buttonHeight: 28
                                    onClicked: libraryStore.restoreFromTrash(trashCard.modelData.id)
                                }
                                FolioIconButton {
                                    iconName: "delete_outline"
                                    iconSize: 16
                                    buttonSize: 28
                                    iconColor: FolioTheme.danger
                                    toolTipText: "完全に削除"
                                    onClicked: {
                                        permanentDeleteConfirmDialog.targetId = trashCard.modelData.id
                                        permanentDeleteConfirmDialog.targetTitle = trashCard.modelData.title
                                        permanentDeleteConfirmDialog.open()
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Drag & Drop Overlay
            Rectangle {
                anchors.fill: parent
                anchors.margins: 12
                visible: root.isDropTargeted
                radius: FolioTheme.radiusLarge
                color: Qt.rgba(FolioTheme.focusAccent.r, FolioTheme.focusAccent.g, FolioTheme.focusAccent.b, 0.08)
                border.width: 2
                border.color: FolioTheme.focusAccent

                Rectangle {
                    anchors.centerIn: parent
                    width: dropHintCol.implicitWidth + 44
                    height: dropHintCol.implicitHeight + 28
                    radius: FolioTheme.radiusMedium
                    color: FolioTheme.surfaceContainerLowest
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    ColumnLayout {
                        id: dropHintCol
                        anchors.centerIn: parent
                        spacing: 8

                        MaterialIcon {
                            Layout.alignment: Qt.AlignHCenter
                            iconName: "photo_library"
                            iconSize: 32
                            color: FolioTheme.onSurface
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "ドロップして作品を追加"
                            font.pixelSize: 15
                            font.weight: Font.Medium
                            color: FolioTheme.onSurface
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "カードの上にドロップするとその作品にページを追加します"
                            font.pixelSize: 11
                            color: FolioTheme.onSurfaceVariant
                        }
                    }
                }
            }
        }

        // Unified Bottom Status Bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: FolioTheme.outlineVariant
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            color: FolioTheme.surfaceContainerLow

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 14

                Text {
                    text: root.isTrashView
                        ? (libraryStore.trashCount + " 件（ゴミ箱）")
                        : (libraryStore.filteredArtworkCount + " 作品"
                           + (root.selectionCount > 0 ? "・" + root.selectionCount + " 件選択" : ""))
                    font.pixelSize: 12
                    font.features: ({ "tnum": 1 })
                    color: FolioTheme.onSurfaceVariant
                }

                Text {
                    visible: libraryStore.searchText.trim().length > 0 && !root.isTrashView
                    text: "関連度順で表示中（並び順は検索中は無効）"
                    font.pixelSize: 11
                    color: FolioTheme.onSurfaceVariant
                }

                RowLayout {
                    visible: libraryStore.isIndexingInBackground
                    spacing: 6

                    BusyIndicator {
                        running: visible
                        Layout.preferredWidth: 14
                        Layout.preferredHeight: 14
                    }
                    Text {
                        text: libraryStore.indexingTotal > 0
                            ? "ビジュアル解析中 (" + libraryStore.indexingCompleted + "/" + libraryStore.indexingTotal + ")"
                            : "ビジュアル解析中"
                        font.pixelSize: 12
                        font.features: ({ "tnum": 1 })
                        color: FolioTheme.onSurfaceVariant
                    }
                }

                Text {
                    visible: libraryStore.isSyncing || libraryStore.syncStatusKind === "error"
                    text: libraryStore.isSyncing ? ("同期中: " + libraryStore.syncStatusMessage) : "同期エラー"
                    font.pixelSize: 12
                    color: libraryStore.syncStatusKind === "error" ? FolioTheme.danger : FolioTheme.onSurfaceVariant
                    elide: Text.ElideRight
                    Layout.maximumWidth: 260
                }

                Item { Layout.fillWidth: true }

                RowLayout {
                    visible: !root.isTrashView
                    spacing: 8
                    MaterialIcon {
                        iconName: "photo"
                        iconSize: 13
                        color: FolioTheme.onSurfaceVariant
                    }
                    Slider {
                        id: sizeSlider
                        from: 140
                        to: 320
                        stepSize: 10
                        value: libraryStore.thumbnailSize
                        Layout.preferredWidth: 112
                        onMoved: libraryStore.thumbnailSize = value
                        ToolTip.visible: hovered
                        ToolTip.text: "サムネイルサイズ（Ctrl+ホイールでも変更可）"
                        ToolTip.delay: 600
                    }
                    MaterialIcon {
                        iconName: "photo"
                        iconSize: 18
                        color: FolioTheme.onSurfaceVariant
                    }
                }
            }
        }
    }

    // Shared context menu (single instance for all cards)
    Menu {
        id: cardContextMenu
        property string contextArtworkId: ""
        property string contextTitle: ""
        property bool contextIsFavorite: false
        property bool useSelection: false

        MenuItem {
            visible: !cardContextMenu.useSelection
            height: visible ? implicitHeight : 0
            text: "作品を開く"
            onTriggered: libraryStore.openArtwork(cardContextMenu.contextArtworkId)
        }
        MenuItem {
            text: cardContextMenu.useSelection
                ? (root.selectionCount + " 件をお気に入りに追加")
                : (cardContextMenu.contextIsFavorite ? "お気に入りから外す" : "お気に入りに追加")
            onTriggered: {
                if (cardContextMenu.useSelection) libraryStore.batchSetFavorite(root.selectedIds(), true)
                else libraryStore.toggleFavorite(cardContextMenu.contextArtworkId)
            }
        }
        MenuItem {
            visible: cardContextMenu.useSelection
            height: visible ? implicitHeight : 0
            text: root.selectionCount + " 件を一括編集..."
            onTriggered: root.batchEditRequested(root.selectedIds())
        }
        MenuItem {
            visible: !cardContextMenu.useSelection
            height: visible ? implicitHeight : 0
            text: "似たイラストを探す"
            onTriggered: libraryStore.findSimilarArtworks(cardContextMenu.contextArtworkId)
        }
        MenuItem {
            visible: !cardContextMenu.useSelection
            height: visible ? implicitHeight : 0
            text: cardContextMenu.contextArtworkId.length > 0 && root.isSelected(cardContextMenu.contextArtworkId) ? "選択を解除" : "選択に追加"
            onTriggered: root.toggleSelection(cardContextMenu.contextArtworkId, libraryStore.filteredModel.indexOfArtworkId(cardContextMenu.contextArtworkId))
        }
        MenuSeparator {}
        MenuItem {
            visible: !cardContextMenu.useSelection
            height: visible ? implicitHeight : 0
            text: "画像ページを追加..."
            onTriggered: root.addPagesRequested(cardContextMenu.contextArtworkId)
        }
        MenuItem {
            text: cardContextMenu.useSelection ? (root.selectionCount + " 件を削除") : "作品を削除"
            onTriggered: {
                if (cardContextMenu.useSelection) root.requestDelete(root.selectedIds(), "")
                else root.requestDelete([cardContextMenu.contextArtworkId], cardContextMenu.contextTitle)
            }
        }
    }

    // Quick preview (Space)
    Popup {
        id: quickPreview
        property string artworkId: ""
        property string artworkTitle: ""
        property string artworkArtist: ""
        property string imageUrl: ""
        parent: Overlay.overlay
        anchors.centerIn: Overlay.overlay
        width: Overlay.overlay ? Overlay.overlay.width * 0.82 : 800
        height: Overlay.overlay ? Overlay.overlay.height * 0.86 : 600
        modal: true
        focus: true
        padding: 12
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        onClosed: root.focusGrid()

        background: Rectangle {
            radius: 16
            color: FolioTheme.surfaceContainerLowest
            border.width: 1
            border.color: FolioTheme.outlineVariant
        }

        contentItem: ColumnLayout {
            spacing: 8
            focus: true
            Keys.onSpacePressed: quickPreview.close()
            Keys.onReturnPressed: {
                quickPreview.close()
                libraryStore.openArtwork(quickPreview.artworkId)
            }

            Image {
                Layout.fillWidth: true
                Layout.fillHeight: true
                source: quickPreview.visible ? quickPreview.imageUrl : ""
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                sourceSize.width: 1600
                sourceSize.height: 1600
            }
            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: quickPreview.artworkTitle + "・" + quickPreview.artworkArtist
                    font.pixelSize: 13
                    color: FolioTheme.onSurface
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Text {
                    text: "Space で閉じる・Enter で開く"
                    font.pixelSize: 11
                    color: FolioTheme.onSurfaceVariant
                }
                Button {
                    text: "開く"
                    highlighted: true
                    onClicked: {
                        quickPreview.close()
                        libraryStore.openArtwork(quickPreview.artworkId)
                    }
                }
            }
        }
    }

    FolioConfirmDialog {
        id: deleteGridConfirmDialog
        heading: root.deleteConfirmIds.length > 1 ? (root.deleteConfirmIds.length + " 件の作品を削除しますか？") : "作品を削除しますか？"
        message: (root.deleteConfirmIds.length > 1
                ? (root.deleteConfirmIds.length + " 件の作品をゴミ箱に移動します。")
                : ("「" + root.deleteConfirmTitle + "」をゴミ箱に移動します。"))
            + "\n30日以内ならゴミ箱から復元できます（Ctrl+Z で直前の削除を元に戻せます）。"
        confirmText: "削除"
        destructive: true

        onAccepted: {
            if (root.deleteConfirmIds.length === 1) {
                libraryStore.deleteArtwork(root.deleteConfirmIds[0])
            } else if (root.deleteConfirmIds.length > 1) {
                libraryStore.batchDeleteArtworks(root.deleteConfirmIds)
            }
            root.deleteConfirmIds = []
            root.clearSelection()
            root.focusGrid()
        }
        onRejected: root.focusGrid()
    }

    FolioConfirmDialog {
        id: permanentDeleteConfirmDialog
        property string targetId: ""
        property string targetTitle: ""
        heading: "完全に削除しますか？"
        message: "「" + permanentDeleteConfirmDialog.targetTitle + "」の画像とメタデータを完全に削除します。この操作は元に戻せません。"
        confirmText: "完全に削除"
        destructive: true
        onAccepted: libraryStore.permanentlyDeleteFromTrash(targetId)
    }

    FolioConfirmDialog {
        id: emptyTrashConfirmDialog
        heading: "ゴミ箱を空にしますか？"
        message: "ゴミ箱内の " + libraryStore.trashCount + " 件をすべて完全に削除します。この操作は元に戻せません。"
        confirmText: "空にする"
        destructive: true
        onAccepted: libraryStore.emptyTrash()
    }
}
