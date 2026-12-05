import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    signal openFilePickerRequested()
    signal openXLinkDialogRequested()
    signal addPagesRequested(string artworkId)

    property bool isDropTargeted: false
    property string deleteConfirmArtworkId: ""
    property string deleteConfirmArtworkTitle: ""

    readonly property bool showMatchReason: libraryStore.searchText.trim().length > 0
                                            || libraryStore.similarityAnchorId.length > 0

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Similarity search inline banner
        Rectangle {
            Layout.fillWidth: true
            height: visible ? 44 : 0
            visible: libraryStore.similarityAnchorId.length > 0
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
                    text: "解除"
                    implicitHeight: 28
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
            height: visible ? 40 : 0
            visible: libraryStore.totalArtworkCount > 0 && !libraryStore.aiModelReady && libraryStore.onnxRuntimeAvailable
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
                    implicitWidth: 110
                }

                Button {
                    visible: !libraryStore.isDownloadingAiModel
                    text: "モデルを取得"
                    implicitHeight: 28
                    onClicked: libraryStore.downloadAiModels()
                }

                Button {
                    visible: libraryStore.isDownloadingAiModel
                    text: "中止"
                    implicitHeight: 28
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

        // Main Gallery area
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Empty Library
            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width - 64, 480)
                spacing: 14
                visible: libraryStore.totalArtworkCount === 0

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
                    text: "画像ファイルやフォルダをここにドラッグ＆ドロップするか、ツールバーの「+」からイラストを登録できます。複数枚の画像を1つの作品としてまとめることも可能です。"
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
                visible: libraryStore.totalArtworkCount > 0 && libraryStore.filteredArtworkCount === 0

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
                visible: libraryStore.filteredArtworkCount > 0
                clip: true

                readonly property real desiredCardWidth: libraryStore.thumbnailSize
                readonly property int columnCount: Math.max(1, Math.floor((width + 16) / (desiredCardWidth + 16)))
                readonly property real actualCardWidth: Math.floor((width - (columnCount - 1) * 16) / columnCount)
                readonly property real thumbHeight: Math.round(actualCardWidth * 1.25) // 4:5 aspect ratio

                cellWidth: actualCardWidth + 16
                cellHeight: thumbHeight + 66

                model: libraryStore.filteredModel
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                onContentYChanged: {
                    if (!libraryStore.hasSelectedArtwork) {
                        libraryStore.saveGridOffset(libraryStore.filterContextKey, contentY)
                    }
                }

                Connections {
                    target: libraryStore
                    function onFilterContextKeyChanged() {
                        Qt.callLater(function() {
                            gridView.contentY = libraryStore.savedGridOffset(libraryStore.filterContextKey)
                        })
                    }
                }

                delegate: Item {
                    id: cardDelegate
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
                    height: gridView.thumbHeight + 52

                    readonly property bool hovered: cardMa.containsMouse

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
                                    anchors.fill: parent
                                    source: cardDelegate.coverImageUrl
                                    asynchronous: true
                                    fillMode: Image.PreserveAspectCrop
                                    cache: true
                                    sourceSize.width: 520
                                    sourceSize.height: 650

                                    MaterialIcon {
                                        anchors.centerIn: parent
                                        visible: parent.status !== Image.Ready
                                        iconName: "image"
                                        iconSize: 28
                                        color: FolioTheme.onSurfaceVariant
                                    }
                                }

                                // Subtle border + hover accent
                                Rectangle {
                                    anchors.fill: parent
                                    radius: FolioTheme.radiusMedium
                                    color: "transparent"
                                    border.width: cardDelegate.hovered ? 2 : 1
                                    border.color: cardDelegate.hovered ? FolioTheme.focusAccent : FolioTheme.outlineVariant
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
                            if (mouse.button === Qt.RightButton) {
                                cardContextMenu.popup()
                            } else {
                                libraryStore.openArtwork(cardDelegate.artworkId)
                            }
                        }
                    }

                    Menu {
                        id: cardContextMenu
                        MenuItem {
                            text: "作品を開く"
                            onTriggered: libraryStore.openArtwork(cardDelegate.artworkId)
                        }
                        MenuItem {
                            text: cardDelegate.isFavorite ? "お気に入りから外す" : "お気に入りに追加"
                            onTriggered: libraryStore.toggleFavorite(cardDelegate.artworkId)
                        }
                        MenuItem {
                            text: "似たイラストを探す"
                            onTriggered: libraryStore.findSimilarArtworks(cardDelegate.artworkId)
                        }
                        MenuSeparator {}
                        MenuItem {
                            text: "画像ページを追加..."
                            onTriggered: root.addPagesRequested(cardDelegate.artworkId)
                        }
                        MenuSeparator {}
                        MenuItem {
                            text: "作品を削除"
                            onTriggered: {
                                root.deleteConfirmArtworkId = cardDelegate.artworkId
                                root.deleteConfirmArtworkTitle = cardDelegate.title
                                deleteGridConfirmDialog.open()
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
                    }
                }
            }

            DropArea {
                anchors.fill: parent
                onEntered: function(drag) {
                    if (drag.hasUrls) {
                        root.isDropTargeted = true
                        drag.acceptProposedAction()
                    }
                }
                onExited: root.isDropTargeted = false
                onDropped: function(drop) {
                    root.isDropTargeted = false
                    if (drop.hasUrls) {
                        libraryStore.prepareImportFromUrls(drop.urls)
                    }
                }
            }
        }

        // Bottom Status Bar
        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: FolioTheme.outlineVariant
        }

        Rectangle {
            Layout.fillWidth: true
            height: 36
            color: FolioTheme.surfaceContainerLow

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 14

                Text {
                    text: libraryStore.filteredArtworkCount + " 作品"
                    font.pixelSize: 12
                    font.features: ({ "tnum": 1 })
                    color: FolioTheme.onSurfaceVariant
                }

                RowLayout {
                    visible: libraryStore.isIndexingInBackground
                    spacing: 6

                    BusyIndicator {
                        running: visible
                        implicitWidth: 14
                        implicitHeight: 14
                    }
                    Text {
                        text: libraryStore.indexingTotal > 0
                            ? "検索インデックスを作成中 (" + libraryStore.indexingCompleted + "/" + libraryStore.indexingTotal + ")"
                            : "検索インデックスを作成中"
                        font.pixelSize: 12
                        font.features: ({ "tnum": 1 })
                        color: FolioTheme.onSurfaceVariant
                    }
                }

                Item { Layout.fillWidth: true }

                RowLayout {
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
                        implicitWidth: 112
                        onMoved: libraryStore.thumbnailSize = value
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

    Dialog {
        id: deleteGridConfirmDialog
        anchors.centerIn: Overlay.overlay
        modal: true
        title: "作品を削除しますか？"
        standardButtons: Dialog.Cancel | Dialog.Ok

        Label {
            text: "「" + root.deleteConfirmArtworkTitle + "」を削除します。\nライブラリ内のコピー画像とメタデータが削除されます。"
            wrapMode: Text.WordWrap
        }

        onAccepted: {
            if (root.deleteConfirmArtworkId.length > 0) {
                libraryStore.deleteArtwork(root.deleteConfirmArtworkId)
                root.deleteConfirmArtworkId = ""
            }
        }
    }
}
