import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    signal addPagesRequested(string artworkId)

    readonly property var art: libraryStore.selectedArtwork
    readonly property var pages: libraryStore.selectedArtworkPages
    readonly property int pageCount: pages ? pages.length : 0
    readonly property int pageIndex: Math.max(0, Math.min(libraryStore.currentPageIndex, Math.max(0, pageCount - 1)))
    readonly property var currentPage: (pageCount > 0 && pageIndex < pageCount) ? pages[pageIndex] : null

    property bool hudVisible: true
    property bool isDropTargeted: false
    property real swipeAccumX: 0
    property real swipeAccumY: 0

    FocusScope {
        id: keyScope
        anchors.fill: parent
        focus: true

        Keys.onLeftPressed: {
            if (libraryStore.viewerLayoutMode === "singlePage" && pageIndex > 0) {
                libraryStore.jumpToPage(pageIndex - 1)
            }
        }
        Keys.onRightPressed: {
            if (libraryStore.viewerLayoutMode === "singlePage" && pageIndex + 1 < pageCount) {
                libraryStore.jumpToPage(pageIndex + 1)
            }
        }
        Keys.onUpPressed: {
            if (libraryStore.viewerLayoutMode === "verticalScroll" && verticalList.contentY > 0) {
                verticalList.contentY = Math.max(0, verticalList.contentY - 120)
            }
        }
        Keys.onDownPressed: {
            if (libraryStore.viewerLayoutMode === "verticalScroll") {
                var maxY = Math.max(0, verticalList.contentHeight - verticalList.height)
                verticalList.contentY = Math.min(maxY, verticalList.contentY + 120)
            }
        }
        Keys.onEscapePressed: {
            if (libraryStore.fullScreenPresentation) {
                libraryStore.fullScreenPresentation = false
            } else {
                libraryStore.closeArtwork()
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // Main Artwork Canvas
        Rectangle {
            id: canvasArea
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: FolioTheme.darkMode ? "#0D0E10" : "#F3F4F7"
            clip: true

            // Single Page Zoomable Mode
            Flickable {
                id: singleFlick
                anchors.fill: parent
                visible: libraryStore.viewerLayoutMode === "singlePage" && root.currentPage !== null
                interactive: libraryStore.zoomScale > 1.02
                boundsBehavior: Flickable.StopAtBounds
                clip: true

                readonly property real fitWidth: {
                    if (!root.currentPage || pageImage.implicitWidth <= 0 || pageImage.implicitHeight <= 0)
                        return Math.max(1, width - 32)
                    var availW = Math.max(100, width - 32)
                    var availH = Math.max(100, height - 32)
                    var ratio = pageImage.implicitWidth / pageImage.implicitHeight
                    return (availW / availH > ratio) ? (availH * ratio) : availW
                }
                readonly property real fitHeight: {
                    if (!root.currentPage || pageImage.implicitWidth <= 0 || pageImage.implicitHeight <= 0)
                        return Math.max(1, height - 32)
                    var availW = Math.max(100, width - 32)
                    var availH = Math.max(100, height - 32)
                    var ratio = pageImage.implicitWidth / pageImage.implicitHeight
                    return (availW / availH > ratio) ? availH : (availW / ratio)
                }

                readonly property real scaledW: fitWidth * libraryStore.zoomScale
                readonly property real scaledH: fitHeight * libraryStore.zoomScale

                contentWidth: Math.max(width, scaledW)
                contentHeight: Math.max(height, scaledH)

                Item {
                    width: singleFlick.contentWidth
                    height: singleFlick.contentHeight

                    Image {
                        id: pageImage
                        anchors.centerIn: parent
                        width: singleFlick.scaledW
                        height: singleFlick.scaledH
                        source: root.currentPage ? root.currentPage.fullUrl : ""
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        smooth: true
                        mipmap: true

                        onStatusChanged: {
                            if (status === Image.Ready) {
                                singleFlick.contentX = Math.max(0, (singleFlick.contentWidth - singleFlick.width) / 2)
                                singleFlick.contentY = Math.max(0, (singleFlick.contentHeight - singleFlick.height) / 2)
                            }
                        }
                    }

                    PinchHandler {
                        id: pinchHandler
                        target: null
                        property real startScale: 1.0
                        onActiveChanged: {
                            if (active) {
                                startScale = libraryStore.zoomScale
                            }
                        }
                        onScaleChanged: {
                            libraryStore.zoomScale = startScale * activeScale
                        }
                    }

                    WheelHandler {
                        acceptedModifiers: Qt.ControlModifier
                        onWheel: function(event) {
                            libraryStore.zoomScale = libraryStore.computeWheelZoomScale(
                                libraryStore.zoomScale, event.angleDelta.y)
                            event.accepted = true
                        }
                    }

                    TapHandler {
                        onDoubleTapped: libraryStore.toggleDoubleClickZoom()
                        onSingleTapped: {
                            keyScope.forceActiveFocus()
                            if (libraryStore.fullScreenPresentation) {
                                root.hudVisible = !root.hudVisible
                            }
                        }
                    }

                    // Horizontal swipe page turn when fit (zoom <= 1.02)
                    DragHandler {
                        id: swipeHandler
                        target: null
                        enabled: libraryStore.zoomScale <= 1.02 && root.pageCount > 1
                        property real dragStartX: 0
                        property real dragStartY: 0
                        onActiveChanged: {
                            if (active) {
                                dragStartX = centroid.position.x
                                dragStartY = centroid.position.y
                            } else {
                                var dx = centroid.position.x - dragStartX
                                var dy = centroid.position.y - dragStartY
                                var dir = libraryStore.computeSwipePageTurnDirection(dx, dy, libraryStore.zoomScale)
                                if (dir !== 0) {
                                    var nextIdx = root.pageIndex + dir
                                    if (nextIdx >= 0 && nextIdx < root.pageCount) {
                                        libraryStore.jumpToPage(nextIdx)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Vertical Scroll Manga / Multi-page Mode
            ListView {
                id: verticalList
                anchors.fill: parent
                anchors.topMargin: 56
                anchors.bottomMargin: 24
                visible: libraryStore.viewerLayoutMode === "verticalScroll"
                model: root.pages
                spacing: 16
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }

                delegate: Item {
                    required property var modelData
                    required property int index
                    width: verticalList.width
                    readonly property real aspect: (modelData.pixelWidth > 0 && modelData.pixelHeight > 0)
                        ? (modelData.pixelHeight / modelData.pixelWidth)
                        : (vImage.implicitWidth > 0 ? (vImage.implicitHeight / vImage.implicitWidth) : 1.35)
                    readonly property real targetW: Math.min(verticalList.width - 48, 980) * libraryStore.zoomScale
                    height: targetW * aspect + 26

                    Column {
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 4

                        Image {
                            id: vImage
                            width: targetW
                            height: targetW * aspect
                            source: modelData.fullUrl
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                            smooth: true
                            mipmap: true
                        }

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: (index + 1) + " / " + root.pageCount
                            font.pixelSize: 11
                            color: FolioTheme.onSurfaceVariant
                        }
                    }

                    TapHandler {
                        onTapped: libraryStore.jumpToPage(index)
                    }
                }
            }

            // Previous Page Edge Button (SinglePage)
            Rectangle {
                visible: libraryStore.viewerLayoutMode === "singlePage" && root.pageIndex > 0 && root.hudVisible
                anchors.left: parent.left
                anchors.leftMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                width: 40
                height: 40
                radius: 20
                color: prevPageMa.containsMouse ? FolioTheme.surfaceContainerHigh : Qt.rgba(FolioTheme.surfaceContainerLow.r, FolioTheme.surfaceContainerLow.g, FolioTheme.surfaceContainerLow.b, 0.88)
                border.width: 1
                border.color: FolioTheme.outlineVariant

                MaterialIcon {
                    anchors.centerIn: parent
                    iconName: "chevron_left"
                    iconSize: 22
                    color: FolioTheme.onSurface
                }

                MouseArea {
                    id: prevPageMa
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: libraryStore.jumpToPage(root.pageIndex - 1)
                }
            }

            // Next Page Edge Button (SinglePage)
            Rectangle {
                visible: libraryStore.viewerLayoutMode === "singlePage" && root.pageIndex + 1 < root.pageCount && root.hudVisible
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                width: 40
                height: 40
                radius: 20
                color: nextPageMa.containsMouse ? FolioTheme.surfaceContainerHigh : Qt.rgba(FolioTheme.surfaceContainerLow.r, FolioTheme.surfaceContainerLow.g, FolioTheme.surfaceContainerLow.b, 0.88)
                border.width: 1
                border.color: FolioTheme.outlineVariant

                MaterialIcon {
                    anchors.centerIn: parent
                    iconName: "chevron_right"
                    iconSize: 22
                    color: FolioTheme.onSurface
                }

                MouseArea {
                    id: nextPageMa
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: libraryStore.jumpToPage(root.pageIndex + 1)
                }
            }

            // Top Floating HUD Pill Bar
            RowLayout {
                id: topHud
                visible: root.hudVisible
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: 14
                spacing: 10

                // Left navigation & artwork summary pill
                Rectangle {
                    id: leftPill
                    Layout.preferredHeight: 38
                    Layout.preferredWidth: Math.min(leftPillRow.implicitWidth + 24, Math.max(120, topHud.width - rightPill.width - 14))
                    Layout.maximumWidth: Math.max(120, topHud.width - rightPill.width - 14)
                    radius: 19
                    clip: true
                    color: Qt.rgba(FolioTheme.surfaceContainerLow.r, FolioTheme.surfaceContainerLow.g, FolioTheme.surfaceContainerLow.b, 0.94)
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    RowLayout {
                        id: leftPillRow
                        anchors.fill: parent
                        anchors.leftMargin: 6
                        anchors.rightMargin: 12
                        spacing: 6

                        Rectangle {
                            width: 28
                            height: 28
                            radius: 14
                            color: backGalleryMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"

                            MaterialIcon {
                                anchors.centerIn: parent
                                iconName: "arrow_back"
                                iconSize: 18
                                color: FolioTheme.onSurface
                            }

                            MouseArea {
                                id: backGalleryMa
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    libraryStore.fullScreenPresentation = false
                                    libraryStore.closeArtwork()
                                }
                            }
                            ToolTip.visible: backGalleryMa.containsMouse
                            ToolTip.text: "ギャラリーに戻る (Esc)"
                        }

                        Text {
                            text: (root.art && root.art.displayTitle) ? root.art.displayTitle : ""
                            font.pixelSize: 13
                            font.weight: Font.Medium
                            color: FolioTheme.onSurface
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            Layout.maximumWidth: 220
                        }

                        Text {
                            visible: !!(root.art && root.art.artist && root.art.artist.length > 0)
                            text: "・" + (root.art ? root.art.artist : "")
                            font.pixelSize: 12
                            color: FolioTheme.onSurfaceVariant
                            elide: Text.ElideRight
                            Layout.maximumWidth: 140
                        }

                        Text {
                            visible: root.pageCount > 1
                            text: (root.pageIndex + 1) + "/" + root.pageCount
                            font.pixelSize: 11
                            color: FolioTheme.onSurfaceVariant
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                // Right viewer tools pill
                Rectangle {
                    id: rightPill
                    Layout.preferredHeight: 38
                    Layout.preferredWidth: rightPillRow.implicitWidth + 16
                    radius: 19
                    color: Qt.rgba(FolioTheme.surfaceContainerLow.r, FolioTheme.surfaceContainerLow.g, FolioTheme.surfaceContainerLow.b, 0.94)
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    Row {
                        id: rightPillRow
                        anchors.centerIn: parent
                        spacing: 4

                        // Favorite toggle
                        Rectangle {
                            width: 30
                            height: 30
                            radius: 15
                            color: hudFavMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                            MaterialIcon {
                                anchors.centerIn: parent
                                iconName: "star"
                                filled: !!(root.art && root.art.isFavorite)
                                iconSize: 18
                                color: (root.art && root.art.isFavorite) ? FolioTheme.favoriteStar : FolioTheme.onSurface
                            }
                            MouseArea {
                                id: hudFavMa
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: if (root.art && root.art.id) libraryStore.toggleFavorite(root.art.id)
                            }
                            ToolTip.visible: hudFavMa.containsMouse
                            ToolTip.text: "お気に入り"
                        }

                        // Layout mode toggle
                        Rectangle {
                            visible: root.pageCount > 1
                            width: layoutLbl.implicitWidth + 16
                            height: 28
                            radius: 14
                            anchors.verticalCenter: parent.verticalCenter
                            color: layoutMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                            Text {
                                id: layoutLbl
                                anchors.centerIn: parent
                                text: libraryStore.viewerLayoutMode === "verticalScroll" ? "単ページ" : "縦読み"
                                font.pixelSize: 11
                                color: FolioTheme.onSurface
                            }
                            MouseArea {
                                id: layoutMa
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    libraryStore.viewerLayoutMode = (libraryStore.viewerLayoutMode === "singlePage")
                                        ? "verticalScroll" : "singlePage"
                                }
                            }
                            ToolTip.visible: layoutMa.containsMouse
                            ToolTip.text: "表示形式を切り替え"
                        }

                        // Zoom out / reset / in
                        Rectangle {
                            width: 28
                            height: 28
                            radius: 14
                            anchors.verticalCenter: parent.verticalCenter
                            color: zOutMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                            MaterialIcon {
                                anchors.centerIn: parent
                                iconName: "remove"
                                iconSize: 16
                                color: FolioTheme.onSurface
                            }
                            MouseArea {
                                id: zOutMa
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: libraryStore.zoomOut()
                            }
                            ToolTip.visible: zOutMa.containsMouse
                            ToolTip.text: "縮小 (Ctrl+-)"
                        }

                        Rectangle {
                            width: zPctLbl.implicitWidth + 12
                            height: 28
                            radius: 14
                            anchors.verticalCenter: parent.verticalCenter
                            color: zResetMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                            Text {
                                id: zPctLbl
                                anchors.centerIn: parent
                                text: Math.round(libraryStore.zoomScale * 100) + "%"
                                font.pixelSize: 11
                                color: FolioTheme.onSurface
                            }
                            MouseArea {
                                id: zResetMa
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: libraryStore.resetZoom()
                            }
                            ToolTip.visible: zResetMa.containsMouse
                            ToolTip.text: "倍率をリセット (Ctrl+0)"
                        }

                        Rectangle {
                            width: 28
                            height: 28
                            radius: 14
                            anchors.verticalCenter: parent.verticalCenter
                            color: zInMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                            MaterialIcon {
                                anchors.centerIn: parent
                                iconName: "add"
                                iconSize: 16
                                color: FolioTheme.onSurface
                            }
                            MouseArea {
                                id: zInMa
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: libraryStore.zoomIn()
                            }
                            ToolTip.visible: zInMa.containsMouse
                            ToolTip.text: "拡大 (Ctrl++)"
                        }

                        // Find similar
                        Rectangle {
                            width: 30
                            height: 30
                            radius: 15
                            opacity: (root.art && root.art.canFindSimilar) ? 1.0 : 0.4
                            color: hudSimMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                            MaterialIcon {
                                anchors.centerIn: parent
                                iconName: "filter_none"
                                iconSize: 16
                                color: FolioTheme.onSurface
                            }
                            MouseArea {
                                id: hudSimMa
                                anchors.fill: parent
                                hoverEnabled: true
                                enabled: !!(root.art && root.art.canFindSimilar)
                                cursorShape: Qt.PointingHandCursor
                                onClicked: libraryStore.findSimilarArtworks(root.art.id)
                            }
                            ToolTip.visible: hudSimMa.containsMouse
                            ToolTip.text: "似たイラストを探す"
                        }

                        // Fullscreen toggle
                        Rectangle {
                            width: 30
                            height: 30
                            radius: 15
                            color: fsMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                            MaterialIcon {
                                anchors.centerIn: parent
                                iconName: libraryStore.fullScreenPresentation ? "fullscreen_exit" : "fullscreen"
                                iconSize: 18
                                color: FolioTheme.onSurface
                            }
                            MouseArea {
                                id: fsMa
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: libraryStore.fullScreenPresentation = !libraryStore.fullScreenPresentation
                            }
                            ToolTip.visible: fsMa.containsMouse
                            ToolTip.text: libraryStore.fullScreenPresentation ? "フルスクリーン解除 (F)" : "フルスクリーン表示 (F)"
                        }

                        // Inspector toggle
                        Rectangle {
                            visible: !libraryStore.fullScreenPresentation
                            width: 30
                            height: 30
                            radius: 15
                            color: libraryStore.inspectorVisible ? FolioTheme.primaryContainer : (inspMa.containsMouse ? FolioTheme.hoverOverlay : "transparent")
                            MaterialIcon {
                                anchors.centerIn: parent
                                iconName: "dock_to_right"
                                iconSize: 17
                                color: FolioTheme.onSurface
                            }
                            MouseArea {
                                id: inspMa
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: libraryStore.inspectorVisible = !libraryStore.inspectorVisible
                            }
                            ToolTip.visible: inspMa.containsMouse
                            ToolTip.text: "インスペクタ表示切り替え"
                        }
                    }
                }
            }

            // Bottom Page Dots / Counter Pill
            Rectangle {
                visible: root.pageCount > 1 && libraryStore.viewerLayoutMode === "singlePage" && root.hudVisible
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 14
                anchors.horizontalCenter: parent.horizontalCenter
                height: 28
                width: pageDotsRow.implicitWidth + 20
                radius: 14
                color: Qt.rgba(FolioTheme.surfaceContainerLow.r, FolioTheme.surfaceContainerLow.g, FolioTheme.surfaceContainerLow.b, 0.90)
                border.width: 1
                border.color: FolioTheme.outlineVariant

                Row {
                    id: pageDotsRow
                    anchors.centerIn: parent
                    spacing: 6

                    Repeater {
                        model: root.pageCount <= 18 ? root.pageCount : 0
                        delegate: Rectangle {
                            required property int index
                            width: index === root.pageIndex ? 16 : 6
                            height: 6
                            radius: 3
                            anchors.verticalCenter: parent.verticalCenter
                            color: index === root.pageIndex ? FolioTheme.onSurface : FolioTheme.outlineVariant

                            MouseArea {
                                anchors.fill: parent
                                anchors.margins: -3
                                cursorShape: Qt.PointingHandCursor
                                onClicked: libraryStore.jumpToPage(index)
                            }
                        }
                    }

                    Text {
                        visible: root.pageCount > 18
                        text: (root.pageIndex + 1) + " / " + root.pageCount + " ページ"
                        font.pixelSize: 11
                        color: FolioTheme.onSurface
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }

            // DropArea to append pages directly into the open artwork
            DropArea {
                anchors.fill: parent
                keys: ["text/uri-list"]
                onEntered: function(drag) {
                    if (drag.hasUrls) {
                        root.isDropTargeted = true
                        drag.acceptProposedAction()
                    }
                }
                onExited: root.isDropTargeted = false
                onDropped: function(drop) {
                    root.isDropTargeted = false
                    if (drop.hasUrls && root.art && root.art.id) {
                        libraryStore.appendPagesFromUrls(drop.urls, root.art.id)
                        drop.acceptProposedAction()
                    }
                }
            }

            Rectangle {
                anchors.fill: parent
                anchors.margins: 10
                radius: 12
                visible: root.isDropTargeted
                color: Qt.rgba(FolioTheme.focusAccent.r, FolioTheme.focusAccent.g, FolioTheme.focusAccent.b, 0.08)
                border.width: 2
                border.color: FolioTheme.focusAccent

                Rectangle {
                    anchors.centerIn: parent
                    width: appendLbl.implicitWidth + 32
                    height: 44
                    radius: 22
                    color: FolioTheme.surfaceContainerLowest
                    border.width: 1
                    border.color: FolioTheme.focusAccent
                    Text {
                        id: appendLbl
                        anchors.centerIn: parent
                        text: "ドロップしてこの作品にページを追加"
                        font.pixelSize: 13
                        font.weight: Font.Medium
                        color: FolioTheme.onSurface
                    }
                }
            }
        }

        // Right Inspector Pane
        InspectorPane {
            id: inspectorPane
            visible: libraryStore.inspectorVisible && !libraryStore.fullScreenPresentation
            Layout.preferredWidth: 320
            Layout.minimumWidth: 280
            Layout.maximumWidth: 380
            Layout.fillHeight: true
            onAddPagesRequested: function(artworkId) { root.addPagesRequested(artworkId) }
        }
    }
}
