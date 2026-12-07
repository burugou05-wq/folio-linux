pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: FolioTheme.surfaceContainerLow

    signal addPagesRequested(string artworkId)
    signal exitFocusRequested()

    property string confirmDeleteId: ""

    readonly property var art: libraryStore.selectedArtwork
    readonly property var links: libraryStore.selectedArtworkLinks
    readonly property string artId: art && art.id ? art.id : ""
    readonly property int pageCount: libraryStore.selectedPagesModel ? libraryStore.selectedPagesModel.count : 0

    // The artwork whose values are currently loaded into the draft fields
    property string boundArtId: ""
    property bool titleDirty: false
    property bool artistDirty: false
    property bool seriesDirty: false
    property bool noteDirty: false
    property bool syncingFields: false

    // Commit pending edits to the artwork they were typed for, then load the new one
    onArtIdChanged: {
        commitDirtyFields()
        boundArtId = artId
        confirmDeleteId = ""
        reloadAllFields()
    }

    // Same artwork updated (edits, sync, analysis): refresh only untouched fields
    onArtChanged: {
        if (artId === boundArtId) {
            refreshCleanFields()
        }
    }

    function commitDirtyFields() {
        if (boundArtId.length === 0) return
        const targetId = boundArtId
        if (titleDirty) libraryStore.updateArtworkTitle(targetId, titleField.text)
        if (artistDirty) libraryStore.updateArtworkArtist(targetId, artistField.text)
        if (seriesDirty) libraryStore.updateArtworkSourceSeries(targetId, seriesField.text)
        if (noteDirty) libraryStore.updateArtworkNote(targetId, noteArea.text)
        titleDirty = false
        artistDirty = false
        seriesDirty = false
        noteDirty = false
    }

    function reloadAllFields() {
        syncingFields = true
        titleField.text = (art && art.title) ? art.title : ""
        artistField.text = (art && art.artist) ? art.artist : ""
        seriesField.text = (art && art.sourceSeries) ? art.sourceSeries : ""
        noteArea.text = (art && art.note) ? art.note : ""
        titleDirty = false
        artistDirty = false
        seriesDirty = false
        noteDirty = false
        syncingFields = false
    }

    function refreshCleanFields() {
        if (!art || !art.id) return
        syncingFields = true
        if (!titleDirty) titleField.text = art.title || ""
        if (!artistDirty) artistField.text = art.artist || ""
        if (!seriesDirty) seriesField.text = art.sourceSeries || ""
        if (!noteDirty) noteArea.text = art.note || ""
        syncingFields = false
    }

    Component.onDestruction: commitDirtyFields()

    // Left 1px divider
    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: FolioTheme.outlineVariant
    }

    component InspectorSectionTitle: Text {
        property string label: ""
        text: label
        font.pixelSize: 12
        font.weight: Font.Medium
        color: FolioTheme.onSurfaceVariant
        Layout.topMargin: 8
    }

    component SegmentedButton: AbstractButton {
        id: segBtn
        property bool active: false
        Layout.preferredHeight: 30
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        Accessible.name: text

        background: Rectangle {
            radius: 6
            color: segBtn.active ? FolioTheme.surfaceContainerLowest : (segBtn.hovered ? FolioTheme.hoverOverlay : "transparent")
            border.width: segBtn.visualFocus ? 2 : (segBtn.active ? 1 : 0)
            border.color: segBtn.visualFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
        }

        contentItem: Text {
            text: segBtn.text
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.pixelSize: 12
            font.weight: segBtn.active ? Font.Medium : Font.Normal
            color: segBtn.active ? FolioTheme.onSurface : FolioTheme.onSurfaceVariant
        }
    }

    component DraftTextField: TextField {
        id: draftField
        Layout.fillWidth: true
        topPadding: 8
        bottomPadding: 8
        leftPadding: 10
        rightPadding: 10
        font.pixelSize: 13
        color: FolioTheme.onSurface
        selectByMouse: true
        background: Rectangle {
            radius: 8
            color: FolioTheme.surfaceContainerLowest
            border.width: draftField.activeFocus ? 1.5 : 1
            border.color: draftField.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
        }
    }

    Flickable {
        id: scrollArea
        anchors.fill: parent
        anchors.leftMargin: 1
        contentWidth: width
        contentHeight: mainColumn.implicitHeight + 28
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
        }

        ColumnLayout {
            id: mainColumn
            width: scrollArea.width - 28
            x: 14
            y: 12
            spacing: 10
            visible: root.artId.length > 0

            // Top summary header
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Text {
                    text: "作品情報"
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    color: FolioTheme.onSurface
                    Layout.fillWidth: true
                }

                FolioIconButton {
                    iconName: "star"
                    filled: !!(root.art && root.art.isFavorite)
                    iconSize: 18
                    buttonSize: 28
                    iconColor: (root.art && root.art.isFavorite) ? FolioTheme.favoriteStar : FolioTheme.onSurfaceVariant
                    toolTipText: (root.art && root.art.isFavorite) ? "お気に入りを解除" : "お気に入りに追加"
                    onClicked: libraryStore.toggleFavorite(root.artId)
                }

                FolioIconButton {
                    iconName: "close"
                    iconSize: 17
                    buttonSize: 28
                    iconColor: FolioTheme.onSurfaceVariant
                    toolTipText: "インスペクタを閉じる (I)"
                    onClicked: libraryStore.inspectorVisible = false
                }
            }

            // Title
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Text {
                    text: "タイトル"
                    font.pixelSize: 12
                    color: FolioTheme.onSurfaceVariant
                }
                DraftTextField {
                    id: titleField
                    placeholderText: (text.length === 0 && !activeFocus) ? "無題" : ""
                    onTextEdited: if (!root.syncingFields) root.titleDirty = true
                    onEditingFinished: {
                        if (root.titleDirty && root.boundArtId.length > 0) {
                            root.titleDirty = false
                            libraryStore.updateArtworkTitle(root.boundArtId, text)
                        }
                    }
                    Keys.onReturnPressed: {
                        editingFinished()
                        root.exitFocusRequested()
                    }
                    Keys.onEscapePressed: root.exitFocusRequested()
                }
            }

            // Artist
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Text {
                    text: "作者"
                    font.pixelSize: 12
                    color: FolioTheme.onSurfaceVariant
                }
                DraftTextField {
                    id: artistField
                    placeholderText: (text.length === 0 && !activeFocus) ? "作者名" : ""
                    onTextEdited: if (!root.syncingFields) root.artistDirty = true
                    onEditingFinished: {
                        if (root.artistDirty && root.boundArtId.length > 0) {
                            root.artistDirty = false
                            libraryStore.updateArtworkArtist(root.boundArtId, text)
                        }
                    }
                    Keys.onReturnPressed: {
                        editingFinished()
                        root.exitFocusRequested()
                    }
                    Keys.onEscapePressed: root.exitFocusRequested()
                }
                SingleValueSuggestionsRow {
                    Layout.fillWidth: true
                    suggestionKind: "artist"
                    query: artistField.text
                    currentValue: artistField.text
                    onSelected: function(value) {
                        root.syncingFields = true
                        artistField.text = value
                        root.syncingFields = false
                        root.artistDirty = false
                        libraryStore.updateArtworkArtist(root.boundArtId, value)
                    }
                }
            }

            // WorkKind & MediaKind toggles
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Text {
                        text: "区分"
                        font.pixelSize: 12
                        color: FolioTheme.onSurfaceVariant
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 36
                        radius: 8
                        color: FolioTheme.surfaceContainer
                        border.width: 1
                        border.color: FolioTheme.outlineVariant

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 3
                            spacing: 2
                            SegmentedButton {
                                Layout.fillWidth: true
                                text: "オリジナル"
                                active: !!(root.art && root.art.workKind === "original")
                                onClicked: libraryStore.updateSelectedWorkKind("original")
                            }
                            SegmentedButton {
                                Layout.fillWidth: true
                                text: "二次創作"
                                active: !!(root.art && root.art.workKind === "derivative")
                                onClicked: libraryStore.updateSelectedWorkKind("derivative")
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Text {
                        text: "種別"
                        font.pixelSize: 12
                        color: FolioTheme.onSurfaceVariant
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 36
                        radius: 8
                        color: FolioTheme.surfaceContainer
                        border.width: 1
                        border.color: FolioTheme.outlineVariant

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 3
                            spacing: 2
                            SegmentedButton {
                                Layout.fillWidth: true
                                text: "イラスト"
                                active: !root.art || root.art.mediaKind === "illustration"
                                onClicked: libraryStore.updateSelectedMediaKind("illustration")
                            }
                            SegmentedButton {
                                Layout.fillWidth: true
                                text: "漫画"
                                active: !!(root.art && root.art.mediaKind === "manga")
                                onClicked: libraryStore.updateSelectedMediaKind("manga")
                            }
                        }
                    }
                }
            }

            // Source series
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Text {
                    text: "原作・シリーズ"
                    font.pixelSize: 12
                    color: FolioTheme.onSurfaceVariant
                }
                DraftTextField {
                    id: seriesField
                    placeholderText: (text.length === 0 && !activeFocus) ? "原作名 / シリーズ名" : ""
                    onTextEdited: if (!root.syncingFields) root.seriesDirty = true
                    onEditingFinished: {
                        if (root.seriesDirty && root.boundArtId.length > 0) {
                            root.seriesDirty = false
                            libraryStore.updateArtworkSourceSeries(root.boundArtId, text)
                        }
                    }
                    Keys.onReturnPressed: {
                        editingFinished()
                        root.exitFocusRequested()
                    }
                    Keys.onEscapePressed: root.exitFocusRequested()
                }
                SingleValueSuggestionsRow {
                    Layout.fillWidth: true
                    suggestionKind: "series"
                    query: seriesField.text
                    currentValue: seriesField.text
                    onSelected: function(value) {
                        root.syncingFields = true
                        seriesField.text = value
                        root.syncingFields = false
                        root.seriesDirty = false
                        libraryStore.updateArtworkSourceSeries(root.boundArtId, value)
                    }
                }
            }

            // Characters
            ChipTokenEditor {
                Layout.fillWidth: true
                title: "キャラクター"
                placeholder: "キャラクターを追加..."
                suggestionKind: "character"
                items: root.art && root.art.characters ? root.art.characters : []
                allowSelectFilter: true
                onAddRequested: function(token) { libraryStore.addCharacterToSelected(token) }
                onRemoveRequested: function(token) { libraryStore.removeCharacterFromSelected(token) }
                onSelectRequested: function(token) { libraryStore.navigateToFilter("character", token) }
                onExitFocusRequested: root.exitFocusRequested()
            }

            // Tags
            ChipTokenEditor {
                Layout.fillWidth: true
                title: "タグ"
                placeholder: "タグを追加..."
                suggestionKind: "tag"
                items: root.art && root.art.tags ? root.art.tags : []
                allowSelectFilter: true
                onAddRequested: function(token) { libraryStore.addTagToSelected(token) }
                onRemoveRequested: function(token) { libraryStore.removeTagFromSelected(token) }
                onSelectRequested: function(token) { libraryStore.navigateToFilter("tag", token) }
                onExitFocusRequested: root.exitFocusRequested()
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: FolioTheme.outlineVariant
                Layout.topMargin: 4
            }

            // Source Links
            InspectorSectionTitle {
                label: "出典リンク"
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Repeater {
                    model: root.links
                    delegate: Rectangle {
                        id: linkRow
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.preferredHeight: 36
                        radius: 8
                        color: FolioTheme.surfaceContainerLowest
                        border.width: 1
                        border.color: FolioTheme.outlineVariant

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 6
                            spacing: 6

                            Rectangle {
                                Layout.preferredWidth: platLbl.implicitWidth + 10
                                Layout.preferredHeight: 20
                                radius: 4
                                color: FolioTheme.surfaceContainerHigh
                                Text {
                                    id: platLbl
                                    anchors.centerIn: parent
                                    text: linkRow.modelData.platformName || "WEB"
                                    font.pixelSize: 10
                                    font.weight: Font.Medium
                                    color: FolioTheme.onSurfaceVariant
                                }
                            }

                            Text {
                                text: (linkRow.modelData.label && linkRow.modelData.label.length > 0) ? linkRow.modelData.label : linkRow.modelData.urlString
                                font.pixelSize: 12
                                color: linkRow.modelData.valid ? FolioTheme.focusAccent : FolioTheme.onSurfaceVariant
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: linkRow.modelData.valid ? Qt.PointingHandCursor : Qt.ArrowCursor
                                    enabled: !!linkRow.modelData.valid
                                    onClicked: libraryStore.openExternalUrl(linkRow.modelData.urlString)
                                }
                            }

                            FolioIconButton {
                                iconName: "content_copy"
                                iconSize: 14
                                buttonSize: 24
                                iconColor: FolioTheme.onSurfaceVariant
                                toolTipText: "URL をコピー"
                                onClicked: {
                                    libraryStore.copyToClipboard(linkRow.modelData.urlString)
                                    libraryStore.notifyToast("リンクをコピーしました", false)
                                }
                            }

                            FolioIconButton {
                                iconName: "close"
                                iconSize: 14
                                buttonSize: 24
                                iconColor: FolioTheme.onSurfaceVariant
                                toolTipText: "リンクを削除"
                                onClicked: libraryStore.removeSourceLinkFromSelected(linkRow.modelData.id)
                            }
                        }
                    }
                }

                // Add source link inline form
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        id: newLinkUrlField
                        Layout.fillWidth: true
                        placeholderText: "https://x.com/... または pixiv URL"
                        font.pixelSize: 12
                        color: FolioTheme.onSurface
                        selectByMouse: true
                        background: Rectangle {
                            radius: 8
                            color: FolioTheme.surfaceContainerLowest
                            border.width: newLinkUrlField.activeFocus ? 1.5 : 1
                            border.color: newLinkUrlField.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                        }
                        Keys.onReturnPressed: {
                            if (addLinkBtn.enabled) addLinkBtn.clicked()
                        }
                        Keys.onEscapePressed: root.exitFocusRequested()
                    }
                    Button {
                        id: addLinkBtn
                        text: "追加"
                        font.pixelSize: 12
                        Layout.preferredHeight: 34
                        enabled: newLinkUrlField.text.trim().length > 0
                        onClicked: {
                            libraryStore.addSourceLinkToSelected(newLinkUrlField.text.trim(), "")
                            newLinkUrlField.text = ""
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: FolioTheme.outlineVariant
                Layout.topMargin: 4
            }

            // Pages section
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4

                Text {
                    text: "ページ (" + root.pageCount + ")"
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: FolioTheme.onSurfaceVariant
                    Layout.fillWidth: true
                }

                FolioPillButton {
                    text: "ページを追加"
                    iconName: "add"
                    iconSize: 14
                    buttonHeight: 26
                    cornerRadius: 13
                    sidePadding: 7
                    onClicked: root.addPagesRequested(root.artId)
                }
            }

            Text {
                visible: root.pageCount > 1
                text: "左端のつまみをドラッグして並べ替えできます。削除は Ctrl+Z で元に戻せます。"
                font.pixelSize: 10
                color: FolioTheme.onSurfaceVariant
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            ColumnLayout {
                id: pagesColumn
                Layout.fillWidth: true
                spacing: 6
                readonly property real rowStride: 58

                Repeater {
                    model: libraryStore.selectedPagesModel
                    delegate: Rectangle {
                        id: pageRow
                        required property int index
                        required property string pageId
                        required property string thumbUrl
                        required property string originalFileName
                        required property int pixelWidth
                        required property int pixelHeight

                        Layout.fillWidth: true
                        Layout.preferredHeight: 52
                        radius: 8
                        z: dragArea.drag.active || dragArea.pressed ? 10 : 0
                        readonly property bool isCurrent: pageRow.index === libraryStore.currentPageIndex
                        property real dragOffset: 0
                        color: isCurrent ? FolioTheme.primaryContainer : FolioTheme.surfaceContainerLowest
                        border.width: 1
                        border.color: isCurrent ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                        opacity: dragArea.pressed ? 0.85 : 1.0
                        transform: Translate { y: pageRow.dragOffset }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: libraryStore.jumpToPage(pageRow.index)
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 6
                            anchors.leftMargin: 2
                            spacing: 6

                            // Drag handle for reordering
                            Item {
                                visible: root.pageCount > 1
                                Layout.preferredWidth: 16
                                Layout.fillHeight: true
                                MaterialIcon {
                                    anchors.centerIn: parent
                                    iconName: "drag_indicator"
                                    iconSize: 16
                                    color: FolioTheme.onSurfaceVariant
                                }
                                MouseArea {
                                    id: dragArea
                                    anchors.fill: parent
                                    cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                                    preventStealing: true
                                    property real pressY: 0
                                    onPressed: function(mouse) {
                                        pressY = mapToItem(pagesColumn, mouse.x, mouse.y).y
                                    }
                                    onPositionChanged: function(mouse) {
                                        if (!pressed) return
                                        const y = mapToItem(pagesColumn, mouse.x, mouse.y).y
                                        pageRow.dragOffset = y - pressY
                                    }
                                    onReleased: {
                                        const delta = Math.round(pageRow.dragOffset / pagesColumn.rowStride)
                                        const target = Math.max(0, Math.min(root.pageCount - 1, pageRow.index + delta))
                                        pageRow.dragOffset = 0
                                        if (target !== pageRow.index) {
                                            libraryStore.moveSelectedPage(pageRow.index, target)
                                        }
                                    }
                                    onCanceled: pageRow.dragOffset = 0
                                }
                            }

                            Rectangle {
                                Layout.preferredWidth: 38
                                Layout.preferredHeight: 38
                                radius: 5
                                clip: true
                                color: FolioTheme.surfaceContainerHigh
                                Image {
                                    anchors.fill: parent
                                    source: pageRow.thumbUrl
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                    sourceSize.width: 96
                                    sourceSize.height: 96
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1
                                RowLayout {
                                    spacing: 4
                                    Text {
                                        text: (pageRow.index + 1) + "ページ"
                                        font.pixelSize: 12
                                        font.weight: pageRow.isCurrent ? Font.Medium : Font.Normal
                                        color: FolioTheme.onSurface
                                    }
                                    Rectangle {
                                        visible: pageRow.index === 0
                                        Layout.preferredHeight: 16
                                        Layout.preferredWidth: coverLbl.implicitWidth + 8
                                        radius: 4
                                        color: FolioTheme.surfaceContainerHigh
                                        Text {
                                            id: coverLbl
                                            anchors.centerIn: parent
                                            text: "表紙"
                                            font.pixelSize: 9
                                            color: FolioTheme.onSurfaceVariant
                                        }
                                    }
                                }
                                Text {
                                    text: (pageRow.pixelWidth > 0 ? (pageRow.pixelWidth + "x" + pageRow.pixelHeight + " px") : pageRow.originalFileName)
                                    font.pixelSize: 10
                                    color: FolioTheme.onSurfaceVariant
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }

                            FolioIconButton {
                                visible: pageRow.index > 0
                                iconName: "photo_album"
                                iconSize: 14
                                buttonSize: 22
                                iconColor: FolioTheme.onSurfaceVariant
                                toolTipText: "表紙に設定"
                                onClicked: libraryStore.setSelectedCoverPage(pageRow.pageId)
                            }

                            FolioIconButton {
                                visible: root.pageCount > 1
                                enabled: pageRow.index > 0
                                iconName: "keyboard_arrow_up"
                                iconSize: 16
                                buttonSize: 22
                                iconColor: FolioTheme.onSurfaceVariant
                                toolTipText: "上へ移動"
                                onClicked: libraryStore.moveSelectedPage(pageRow.index, pageRow.index - 1)
                            }

                            FolioIconButton {
                                visible: root.pageCount > 1
                                enabled: pageRow.index + 1 < root.pageCount
                                iconName: "keyboard_arrow_down"
                                iconSize: 16
                                buttonSize: 22
                                iconColor: FolioTheme.onSurfaceVariant
                                toolTipText: "下へ移動"
                                onClicked: libraryStore.moveSelectedPage(pageRow.index, pageRow.index + 1)
                            }

                            // Remove page (separated from move buttons; undo via toast / Ctrl+Z)
                            FolioIconButton {
                                visible: root.pageCount > 1
                                Layout.leftMargin: 6
                                iconName: "delete_outline"
                                iconSize: 15
                                buttonSize: 22
                                iconColor: FolioTheme.danger
                                toolTipText: "このページを削除（元に戻せます）"
                                onClicked: libraryStore.removeSelectedPage(pageRow.pageId)
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: FolioTheme.outlineVariant
                Layout.topMargin: 4
            }

            // Visual Analysis & Similarity Search
            InspectorSectionTitle {
                label: "ビジュアル解析"
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8

                Text {
                    visible: !(root.art && root.art.hasVisualAnalysis)
                    text: "解析未実行（バックグラウンドでカラー解析を行います）"
                    font.pixelSize: 11
                    color: FolioTheme.onSurfaceVariant
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                // Color tags
                Flow {
                    Layout.fillWidth: true
                    spacing: 5
                    visible: !!(root.art && root.art.colorTags && root.art.colorTags.length > 0)

                    Repeater {
                        model: (root.art && root.art.colorTags) ? root.art.colorTags : []
                        delegate: Rectangle {
                            id: colorChip
                            required property string modelData
                            height: 22
                            width: cLbl.implicitWidth + 14
                            radius: 11
                            color: FolioTheme.surfaceContainer
                            border.width: 1
                            border.color: FolioTheme.outlineVariant
                            Text {
                                id: cLbl
                                anchors.centerIn: parent
                                text: colorChip.modelData
                                font.pixelSize: 11
                                color: FolioTheme.onSurfaceVariant
                            }
                        }
                    }
                }

                // AI labels
                Flow {
                    Layout.fillWidth: true
                    spacing: 5
                    visible: !!(root.art && root.art.aiLabels && root.art.aiLabels.length > 0)

                    Repeater {
                        model: (root.art && root.art.aiLabels) ? root.art.aiLabels : []
                        delegate: Rectangle {
                            id: aiChip
                            required property string modelData
                            height: 22
                            width: aiLbl.implicitWidth + 14
                            radius: 11
                            color: FolioTheme.primaryContainer
                            Text {
                                id: aiLbl
                                anchors.centerIn: parent
                                text: aiChip.modelData
                                font.pixelSize: 11
                                color: FolioTheme.onPrimaryContainer
                            }
                        }
                    }
                }

                FolioPillButton {
                    Layout.fillWidth: true
                    buttonHeight: 36
                    text: "似たイラストを探す"
                    iconName: "filter_none"
                    iconSize: 15
                    containerColor: FolioTheme.surfaceContainerLowest
                    enabled: !!(root.art && root.art.canFindSimilar)
                    onClicked: libraryStore.findSimilarArtworks(root.artId)
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: FolioTheme.outlineVariant
                Layout.topMargin: 4
            }

            // Note
            InspectorSectionTitle {
                label: "メモ"
            }

            TextArea {
                id: noteArea
                Layout.fillWidth: true
                Layout.minimumHeight: 84
                placeholderText: "メモや制作コメント..."
                font.pixelSize: 12
                color: FolioTheme.onSurface
                wrapMode: TextArea.Wrap
                selectByMouse: true
                background: Rectangle {
                    radius: 8
                    color: FolioTheme.surfaceContainerLowest
                    border.width: noteArea.activeFocus ? 1.5 : 1
                    border.color: noteArea.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                }
                onTextChanged: if (!root.syncingFields && activeFocus) root.noteDirty = true
                onEditingFinished: {
                    if (root.noteDirty && root.boundArtId.length > 0) {
                        root.noteDirty = false
                        libraryStore.updateArtworkNote(root.boundArtId, text)
                    }
                }
                Keys.onEscapePressed: {
                    editingFinished()
                    root.exitFocusRequested()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: FolioTheme.outlineVariant
                Layout.topMargin: 8
            }

            // Delete confirmation inline block
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8
                Layout.topMargin: 4

                FolioPillButton {
                    visible: root.confirmDeleteId !== root.artId
                    Layout.fillWidth: true
                    buttonHeight: 36
                    text: "この作品を削除"
                    iconName: "delete_outline"
                    containerColor: "transparent"
                    hoverContainerColor: Qt.rgba(FolioTheme.danger.r, FolioTheme.danger.g, FolioTheme.danger.b, 0.12)
                    borderColor: Qt.rgba(FolioTheme.danger.r, FolioTheme.danger.g, FolioTheme.danger.b, 0.45)
                    onClicked: root.confirmDeleteId = root.artId
                }

                Rectangle {
                    visible: root.confirmDeleteId === root.artId
                    Layout.fillWidth: true
                    Layout.preferredHeight: confirmCol.implicitHeight + 20
                    radius: 8
                    color: FolioTheme.surfaceContainerLowest
                    border.width: 1
                    border.color: FolioTheme.danger

                    ColumnLayout {
                        id: confirmCol
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 8

                        Text {
                            text: "この作品をゴミ箱に移動しますか？（30日以内なら復元できます）"
                            font.pixelSize: 12
                            color: FolioTheme.onSurface
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Button {
                                text: "キャンセル"
                                Layout.fillWidth: true
                                font.pixelSize: 12
                                onClicked: root.confirmDeleteId = ""
                            }
                            Button {
                                text: "削除する"
                                Layout.fillWidth: true
                                font.pixelSize: 12
                                palette.buttonText: FolioTheme.danger
                                onClicked: {
                                    const target = root.artId
                                    root.confirmDeleteId = ""
                                    libraryStore.deleteArtwork(target)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
