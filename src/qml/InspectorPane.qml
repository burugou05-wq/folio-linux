import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: FolioTheme.surfaceContainerLow

    signal addPagesRequested(string artworkId)

    property string confirmDeleteId: ""

    readonly property var art: libraryStore.selectedArtwork
    readonly property var pages: libraryStore.selectedArtworkPages
    readonly property var links: libraryStore.selectedArtworkLinks
    readonly property string artId: art && art.id ? art.id : ""

    // Keep drafts synced when artwork selection or external edits (e.g. Sync) change
    onArtChanged: {
        syncDraftFields()
        confirmDeleteId = ""
    }

    function syncDraftFields() {
        if (!art || !art.id) {
            titleField.text = ""
            artistField.text = ""
            seriesField.text = ""
            noteArea.text = ""
            return
        }
        if (!titleField.activeFocus) titleField.text = art.title || ""
        if (!artistField.activeFocus) artistField.text = art.artist || ""
        if (!seriesField.activeFocus) seriesField.text = art.sourceSeries || ""
        if (!noteArea.activeFocus) noteArea.text = art.note || ""
    }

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

    component SegmentedButton: Rectangle {
        property string label: ""
        property bool active: false
        signal clicked()

        height: 30
        radius: 6
        color: active ? FolioTheme.surfaceContainerLowest : (ma.containsMouse ? FolioTheme.hoverOverlay : "transparent")
        border.width: active ? 1 : 0
        border.color: FolioTheme.outlineVariant

        Text {
            anchors.centerIn: parent
            text: parent.label
            font.pixelSize: 12
            font.weight: active ? Font.Medium : Font.Normal
            color: active ? FolioTheme.onSurface : FolioTheme.onSurfaceVariant
        }

        MouseArea {
            id: ma
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: parent.clicked()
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

                Rectangle {
                    width: 28
                    height: 28
                    radius: 14
                    color: favMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"

                    MaterialIcon {
                        anchors.centerIn: parent
                        iconName: "star"
                        filled: !!(root.art && root.art.isFavorite)
                        iconSize: 18
                        color: (root.art && root.art.isFavorite) ? FolioTheme.favoriteStar : FolioTheme.onSurfaceVariant
                    }

                    MouseArea {
                        id: favMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: libraryStore.toggleFavorite(root.artId)
                    }
                    ToolTip.visible: favMa.containsMouse
                    ToolTip.text: (root.art && root.art.isFavorite) ? "お気に入りを解除" : "お気に入りに追加"
                }

                Rectangle {
                    width: 28
                    height: 28
                    radius: 14
                    color: closeInspectorMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"

                    MaterialIcon {
                        anchors.centerIn: parent
                        iconName: "close"
                        iconSize: 17
                        color: FolioTheme.onSurfaceVariant
                    }

                    MouseArea {
                        id: closeInspectorMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: libraryStore.inspectorVisible = false
                    }
                    ToolTip.visible: closeInspectorMa.containsMouse
                    ToolTip.text: "インスペクタを閉じる"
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
                TextField {
                    id: titleField
                    Layout.fillWidth: true
                    placeholderText: (text.length === 0 && !activeFocus) ? "無題" : ""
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
                        border.width: titleField.activeFocus ? 1.5 : 1
                        border.color: titleField.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                    }
                    onEditingFinished: {
                        if (root.artId.length > 0 && text !== (root.art.title || "")) {
                            libraryStore.updateSelectedTitle(text)
                        }
                    }
                    Keys.onReturnPressed: {
                        focus = false
                        editingFinished()
                    }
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
                TextField {
                    id: artistField
                    Layout.fillWidth: true
                    placeholderText: (text.length === 0 && !activeFocus) ? "作者名" : ""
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
                        border.width: artistField.activeFocus ? 1.5 : 1
                        border.color: artistField.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                    }
                    onEditingFinished: {
                        if (root.artId.length > 0 && text !== (root.art.artist || "")) {
                            libraryStore.updateSelectedArtist(text)
                        }
                    }
                    Keys.onReturnPressed: {
                        focus = false
                        editingFinished()
                    }
                }
                SingleValueSuggestionsRow {
                    Layout.fillWidth: true
                    suggestionKind: "artist"
                    query: artistField.text
                    currentValue: artistField.text
                    onSelected: function(value) {
                        artistField.text = value
                        libraryStore.updateSelectedArtist(value)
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
                        height: 36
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
                                label: "オリジナル"
                                active: root.art && root.art.workKind === "original"
                                onClicked: libraryStore.updateSelectedWorkKind("original")
                            }
                            SegmentedButton {
                                Layout.fillWidth: true
                                label: "二次創作"
                                active: root.art && root.art.workKind === "derivative"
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
                        height: 36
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
                                label: "イラスト"
                                active: !root.art || root.art.mediaKind === "illustration"
                                onClicked: libraryStore.updateSelectedMediaKind("illustration")
                            }
                            SegmentedButton {
                                Layout.fillWidth: true
                                label: "漫画"
                                active: root.art && root.art.mediaKind === "manga"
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
                TextField {
                    id: seriesField
                    Layout.fillWidth: true
                    placeholderText: (text.length === 0 && !activeFocus) ? "原作名 / シリーズ名" : ""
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
                        border.width: seriesField.activeFocus ? 1.5 : 1
                        border.color: seriesField.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                    }
                    onEditingFinished: {
                        if (root.artId.length > 0 && text !== (root.art.sourceSeries || "")) {
                            libraryStore.updateSelectedSourceSeries(text)
                        }
                    }
                    Keys.onReturnPressed: {
                        focus = false
                        editingFinished()
                    }
                }
                SingleValueSuggestionsRow {
                    Layout.fillWidth: true
                    suggestionKind: "series"
                    query: seriesField.text
                    currentValue: seriesField.text
                    onSelected: function(value) {
                        seriesField.text = value
                        libraryStore.updateSelectedSourceSeries(value)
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
                onSelectRequested: function(token) {
                    libraryStore.closeArtwork()
                    libraryStore.navigateToFilter("character", token)
                }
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
                onSelectRequested: function(token) {
                    libraryStore.closeArtwork()
                    libraryStore.navigateToFilter("tag", token)
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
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
                        required property var modelData
                        Layout.fillWidth: true
                        height: 36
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
                                width: platLbl.implicitWidth + 10
                                height: 20
                                radius: 4
                                color: FolioTheme.surfaceContainerHigh
                                Text {
                                    id: platLbl
                                    anchors.centerIn: parent
                                    text: modelData.platformName || "WEB"
                                    font.pixelSize: 10
                                    font.weight: Font.Medium
                                    color: FolioTheme.onSurfaceVariant
                                }
                            }

                            Text {
                                text: (modelData.label && modelData.label.length > 0) ? modelData.label : modelData.urlString
                                font.pixelSize: 12
                                color: modelData.valid ? FolioTheme.focusAccent : FolioTheme.onSurfaceVariant
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: modelData.valid ? Qt.PointingHandCursor : Qt.ArrowCursor
                                    enabled: !!modelData.valid
                                    onClicked: libraryStore.openExternalUrl(modelData.urlString)
                                }
                            }

                            Rectangle {
                                width: 24
                                height: 24
                                radius: 12
                                color: copyLinkMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                                MaterialIcon {
                                    anchors.centerIn: parent
                                    iconName: "content_copy"
                                    iconSize: 14
                                    color: FolioTheme.onSurfaceVariant
                                }
                                MouseArea {
                                    id: copyLinkMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: libraryStore.copyToClipboard(modelData.urlString)
                                }
                            }

                            Rectangle {
                                width: 24
                                height: 24
                                radius: 12
                                color: delLinkMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                                MaterialIcon {
                                    anchors.centerIn: parent
                                    iconName: "close"
                                    iconSize: 14
                                    color: FolioTheme.onSurfaceVariant
                                }
                                MouseArea {
                                    id: delLinkMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: libraryStore.removeSourceLinkFromSelected(modelData.id)
                                }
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
                        Keys.onReturnPressed: addLinkBtn.clicked()
                    }
                    Button {
                        id: addLinkBtn
                        text: "追加"
                        font.pixelSize: 12
                        implicitHeight: 34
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
                height: 1
                color: FolioTheme.outlineVariant
                Layout.topMargin: 4
            }

            // Pages section
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4

                Text {
                    text: "ページ (" + (root.pages ? root.pages.length : 0) + ")"
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: FolioTheme.onSurfaceVariant
                    Layout.fillWidth: true
                }

                Rectangle {
                    height: 26
                    width: addPageRow.implicitWidth + 14
                    radius: 13
                    color: addPageMa.containsMouse ? FolioTheme.surfaceContainerHigh : FolioTheme.surfaceContainer
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    Row {
                        id: addPageRow
                        anchors.centerIn: parent
                        spacing: 4
                        MaterialIcon {
                            iconName: "add"
                            iconSize: 14
                            color: FolioTheme.onSurface
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            text: "ページを追加"
                            font.pixelSize: 11
                            color: FolioTheme.onSurface
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    MouseArea {
                        id: addPageMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.addPagesRequested(root.artId)
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Repeater {
                    model: root.pages
                    delegate: Rectangle {
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        height: 52
                        radius: 8
                        readonly property bool isCurrent: index === libraryStore.currentPageIndex
                        color: isCurrent ? FolioTheme.primaryContainer : FolioTheme.surfaceContainerLowest
                        border.width: 1
                        border.color: isCurrent ? FolioTheme.focusAccent : FolioTheme.outlineVariant

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: libraryStore.jumpToPage(index)
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 6
                            spacing: 8

                            Rectangle {
                                width: 38
                                height: 38
                                radius: 5
                                clip: true
                                color: FolioTheme.surfaceContainerHigh
                                Image {
                                    anchors.fill: parent
                                    source: modelData.thumbUrl
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1
                                RowLayout {
                                    spacing: 4
                                    Text {
                                        text: (index + 1) + "ページ"
                                        font.pixelSize: 12
                                        font.weight: isCurrent ? Font.Medium : Font.Normal
                                        color: FolioTheme.onSurface
                                    }
                                    Rectangle {
                                        visible: index === 0
                                        height: 16
                                        width: coverLbl.implicitWidth + 8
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
                                    text: (modelData.pixelWidth > 0 ? (modelData.pixelWidth + "x" + modelData.pixelHeight + " px") : modelData.originalFileName)
                                    font.pixelSize: 10
                                    color: FolioTheme.onSurfaceVariant
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }

                            // Cover button when not already index 0
                            Rectangle {
                                visible: index > 0
                                width: 22
                                height: 22
                                radius: 11
                                color: setCoverMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                                MaterialIcon {
                                    anchors.centerIn: parent
                                    iconName: "photo_album"
                                    iconSize: 14
                                    color: FolioTheme.onSurfaceVariant
                                }
                                MouseArea {
                                    id: setCoverMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: libraryStore.setSelectedCoverPage(modelData.id)
                                }
                                ToolTip.visible: setCoverMa.containsMouse
                                ToolTip.text: "表紙に設定"
                            }

                            // Move up
                            Rectangle {
                                visible: root.pages.length > 1
                                width: 22
                                height: 22
                                radius: 11
                                opacity: index > 0 ? 1.0 : 0.3
                                color: upMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                                MaterialIcon {
                                    anchors.centerIn: parent
                                    iconName: "keyboard_arrow_up"
                                    iconSize: 16
                                    color: FolioTheme.onSurfaceVariant
                                }
                                MouseArea {
                                    id: upMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    enabled: index > 0
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: libraryStore.moveSelectedPage(index, index - 1)
                                }
                            }

                            // Move down
                            Rectangle {
                                visible: root.pages.length > 1
                                width: 22
                                height: 22
                                radius: 11
                                opacity: index + 1 < root.pages.length ? 1.0 : 0.3
                                color: downMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                                MaterialIcon {
                                    anchors.centerIn: parent
                                    iconName: "keyboard_arrow_down"
                                    iconSize: 16
                                    color: FolioTheme.onSurfaceVariant
                                }
                                MouseArea {
                                    id: downMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    enabled: index + 1 < root.pages.length
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: libraryStore.moveSelectedPage(index, index + 1)
                                }
                            }

                            // Remove page
                            Rectangle {
                                visible: root.pages.length > 1
                                width: 22
                                height: 22
                                radius: 11
                                color: rmPageMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                                MaterialIcon {
                                    anchors.centerIn: parent
                                    iconName: "close"
                                    iconSize: 14
                                    color: FolioTheme.danger
                                }
                                MouseArea {
                                    id: rmPageMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: libraryStore.removeSelectedPage(modelData.id)
                                }
                                ToolTip.visible: rmPageMa.containsMouse
                                ToolTip.text: "このページを削除"
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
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
                                text: modelData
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
                            required property string modelData
                            height: 22
                            width: aiLbl.implicitWidth + 14
                            radius: 11
                            color: FolioTheme.primaryContainer
                            Text {
                                id: aiLbl
                                anchors.centerIn: parent
                                text: modelData
                                font.pixelSize: 11
                                color: FolioTheme.onPrimaryContainer
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 36
                    radius: 8
                    readonly property bool canSimilar: !!(root.art && root.art.canFindSimilar)
                    opacity: canSimilar ? 1.0 : 0.45
                    color: simBtnMa.containsMouse && canSimilar ? FolioTheme.surfaceContainerHigh : FolioTheme.surfaceContainerLowest
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    Row {
                        anchors.centerIn: parent
                        spacing: 6
                        MaterialIcon {
                            iconName: "filter_none"
                            iconSize: 15
                            color: FolioTheme.onSurface
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            text: "似たイラストを探す"
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: FolioTheme.onSurface
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    MouseArea {
                        id: simBtnMa
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: parent.canSimilar
                        cursorShape: Qt.PointingHandCursor
                        onClicked: libraryStore.findSimilarArtworks(root.artId)
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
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
                onEditingFinished: {
                    if (root.artId.length > 0 && text !== (root.art.note || "")) {
                        libraryStore.updateSelectedNote(text)
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: FolioTheme.outlineVariant
                Layout.topMargin: 8
            }

            // Delete confirmation inline block
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8
                Layout.topMargin: 4

                Rectangle {
                    visible: root.confirmDeleteId !== root.artId
                    Layout.fillWidth: true
                    height: 36
                    radius: 8
                    color: delBtnMa.containsMouse ? Qt.rgba(FolioTheme.danger.r, FolioTheme.danger.g, FolioTheme.danger.b, 0.12) : "transparent"
                    border.width: 1
                    border.color: Qt.rgba(FolioTheme.danger.r, FolioTheme.danger.g, FolioTheme.danger.b, 0.45)

                    Row {
                        anchors.centerIn: parent
                        spacing: 6
                        MaterialIcon {
                            iconName: "delete_outline"
                            iconSize: 16
                            color: FolioTheme.danger
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            text: "この作品を削除"
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: FolioTheme.danger
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    MouseArea {
                        id: delBtnMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.confirmDeleteId = root.artId
                    }
                }

                Rectangle {
                    visible: root.confirmDeleteId === root.artId
                    Layout.fillWidth: true
                    implicitHeight: confirmCol.implicitHeight + 20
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
                            text: "この作品をライブラリから完全に削除しますか？"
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
                                    var target = root.artId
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
