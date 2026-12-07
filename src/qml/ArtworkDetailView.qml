pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

Item {
    id: root

    signal addPagesRequested(string artworkId)

    readonly property var art: libraryStore.selectedArtwork
    readonly property string artId: art && art.id ? art.id : ""
    readonly property int pageCount: libraryStore.selectedPagesModel ? libraryStore.selectedPagesModel.count : 0
    readonly property int pageIndex: Math.max(0, Math.min(libraryStore.currentPageIndex, Math.max(0, pageCount - 1)))
    readonly property bool isRtl: libraryStore.viewerReadingDirection === "rtl"
    readonly property string layoutMode: libraryStore.viewerLayoutMode
    readonly property bool isSingle: layoutMode === "singlePage" || (layoutMode === "twoPage" && pageCount <= 1)
    readonly property bool isTwoPage: layoutMode === "twoPage" && pageCount > 1
    readonly property bool isVertical: layoutMode === "verticalScroll"
    readonly property string currentFullUrl: pageUrlAt(pageIndex)

    // Spread computation for two-page mode (cover alone, then pairs)
    readonly property int spreadStart: pageIndex <= 0 ? 0 : (pageIndex % 2 === 1 ? pageIndex : pageIndex - 1)
    readonly property int spreadEnd: spreadStart === 0 ? 0 : Math.min(spreadStart + 1, pageCount - 1)

    property bool hudVisible: true
    property bool hudHovered: topHudHover.hovered || bottomHudHover.hovered || prevEdgeHover.hovered || nextEdgeHover.hovered
    property bool isDropTargeted: false
    property real wheelAccum: 0

    function pageUrlAt(i: int): string {
        const model = libraryStore.selectedPagesModel
        if (!model || model.revision < 0) return ""
        return model.fullUrlAt(i)
    }

    function focusViewer() {
        if (root.visible) keyScope.forceActiveFocus()
    }

    function showHud() {
        root.hudVisible = true
        hudHideTimer.restart()
    }

    // --- Page navigation (direction-agnostic) ---
    function goNextPage() {
        if (root.isTwoPage) {
            const next = root.spreadStart === 0 ? 1 : root.spreadStart + 2
            if (next < root.pageCount) libraryStore.jumpToPage(next)
        } else if (root.isVertical) {
            scrollVertical(verticalList.height * 0.9)
        } else if (root.pageIndex + 1 < root.pageCount) {
            libraryStore.jumpToPage(root.pageIndex + 1)
        }
    }

    function goPrevPage() {
        if (root.isTwoPage) {
            if (root.spreadStart > 0) libraryStore.jumpToPage(Math.max(0, root.spreadStart - 2))
        } else if (root.isVertical) {
            scrollVertical(-verticalList.height * 0.9)
        } else if (root.pageIndex > 0) {
            libraryStore.jumpToPage(root.pageIndex - 1)
        }
    }

    function goFirstPage() {
        if (root.isVertical) verticalList.positionViewAtBeginning()
        libraryStore.jumpToPage(0)
    }

    function goLastPage() {
        if (root.isVertical) verticalList.positionViewAtEnd()
        libraryStore.jumpToPage(root.pageCount - 1)
    }

    // Visual left/right respect reading direction
    function goLeft() { if (root.isRtl) goNextPage(); else goPrevPage() }
    function goRight() { if (root.isRtl) goPrevPage(); else goNextPage() }

    function scrollVertical(delta: real) {
        const maxY = Math.max(0, verticalList.contentHeight - verticalList.height) + verticalList.originY
        verticalList.contentY = Math.max(verticalList.originY, Math.min(maxY, verticalList.contentY + delta))
    }

    // --- Zoom anchored to a viewport point ---
    function zoomAround(newScale: real, anchorX: real, anchorY: real) {
        if (!root.isSingle) {
            libraryStore.zoomScale = newScale
            return
        }
        const oldW = singleFlick.scaledW
        const oldH = singleFlick.scaledH
        const oldCW = singleFlick.contentWidth
        const oldCH = singleFlick.contentHeight
        const ix = singleFlick.contentX + anchorX - (oldCW - oldW) / 2
        const iy = singleFlick.contentY + anchorY - (oldCH - oldH) / 2
        const u = oldW > 0 ? ix / oldW : 0.5
        const v = oldH > 0 ? iy / oldH : 0.5

        libraryStore.zoomScale = newScale

        const newW = singleFlick.scaledW
        const newH = singleFlick.scaledH
        const newCW = singleFlick.contentWidth
        const newCH = singleFlick.contentHeight
        const cx = (newCW - newW) / 2 + u * newW
        const cy = (newCH - newH) / 2 + v * newH
        singleFlick.contentX = Math.max(0, Math.min(newCW - singleFlick.width, cx - anchorX))
        singleFlick.contentY = Math.max(0, Math.min(newCH - singleFlick.height, cy - anchorY))
    }

    function zoomInCentered() { zoomAround(Math.min(4.0, libraryStore.zoomScale + 0.25), singleFlick.width / 2, singleFlick.height / 2) }
    function zoomOutCentered() { zoomAround(Math.max(0.5, libraryStore.zoomScale - 0.25), singleFlick.width / 2, singleFlick.height / 2) }
    function resetZoomCentered() { zoomAround(1.0, singleFlick.width / 2, singleFlick.height / 2) }

    onVisibleChanged: {
        if (visible) {
            root.hudVisible = true
            Qt.callLater(root.focusViewer)
        }
    }

    onArtIdChanged: {
        root.hudVisible = true
        hudHideTimer.restart()
        if (root.artId.length > 0) {
            Qt.callLater(function() {
                root.focusViewer()
                if (root.isVertical) verticalList.positionViewAtBeginning()
            })
        }
    }

    onPageIndexChanged: {
        if (root.isVertical && verticalList.lastReportedIndex !== root.pageIndex) {
            verticalList.positionViewAtIndex(root.pageIndex, ListView.Beginning)
            verticalList.lastReportedIndex = root.pageIndex
        }
    }

    onLayoutModeChanged: {
        if (root.isVertical) {
            Qt.callLater(function() {
                verticalList.positionViewAtIndex(root.pageIndex, ListView.Beginning)
                verticalList.lastReportedIndex = root.pageIndex
            })
        }
    }

    Connections {
        target: libraryStore
        function onViewerSessionChanged() {
            if (!libraryStore.fullScreenPresentation) {
                root.hudVisible = true
            }
        }
    }

    Timer {
        id: hudHideTimer
        interval: 2600
        repeat: false
        running: root.visible
        onTriggered: {
            if (!root.hudHovered && root.visible) {
                root.hudVisible = false
            } else {
                restart()
            }
        }
    }

    FocusScope {
        id: keyScope
        anchors.fill: parent
        focus: true

        Keys.onPressed: function(event) {
            const ctrl = (event.modifiers & Qt.ControlModifier) !== 0
            const alt = (event.modifiers & Qt.AltModifier) !== 0
            if (alt) return
            switch (event.key) {
            case Qt.Key_Left:
                if (root.isVertical) return
                root.goLeft(); event.accepted = true; break
            case Qt.Key_Right:
                if (root.isVertical) return
                root.goRight(); event.accepted = true; break
            case Qt.Key_Up:
                if (root.isVertical) { root.scrollVertical(-120); event.accepted = true }
                break
            case Qt.Key_Down:
                if (root.isVertical) { root.scrollVertical(120); event.accepted = true }
                break
            case Qt.Key_PageDown:
                root.goNextPage(); event.accepted = true; break
            case Qt.Key_PageUp:
                root.goPrevPage(); event.accepted = true; break
            case Qt.Key_Space:
                if (event.modifiers & Qt.ShiftModifier) root.goPrevPage()
                else root.goNextPage()
                event.accepted = true
                break
            case Qt.Key_Home:
                root.goFirstPage(); event.accepted = true; break
            case Qt.Key_End:
                root.goLastPage(); event.accepted = true; break
            case Qt.Key_BracketLeft:
                libraryStore.openAdjacentArtwork(-1); event.accepted = true; break
            case Qt.Key_BracketRight:
                libraryStore.openAdjacentArtwork(1); event.accepted = true; break
            case Qt.Key_I:
                if (!ctrl) { libraryStore.inspectorVisible = !libraryStore.inspectorVisible; event.accepted = true }
                break
            case Qt.Key_F:
                if (!ctrl) { libraryStore.fullScreenPresentation = !libraryStore.fullScreenPresentation; event.accepted = true }
                break
            case Qt.Key_0:
                if (!ctrl) { root.resetZoomCentered(); event.accepted = true }
                break
            case Qt.Key_Escape:
                if (libraryStore.fullScreenPresentation) {
                    libraryStore.fullScreenPresentation = false
                } else {
                    libraryStore.closeArtwork()
                }
                event.accepted = true
                break
            }
            if (event.accepted) root.showHud()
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

            HoverHandler {
                id: canvasHover
                cursorShape: (libraryStore.fullScreenPresentation && !root.hudVisible) ? Qt.BlankCursor : Qt.ArrowCursor
                onPointChanged: root.showHud()
            }

            // Wheel page turning while fitted (single / two-page)
            WheelHandler {
                id: pageWheel
                enabled: !root.isVertical && (root.isTwoPage || libraryStore.zoomScale <= 1.02)
                acceptedModifiers: Qt.NoModifier
                onWheel: function(event) {
                    root.wheelAccum += event.angleDelta.y
                    if (root.wheelAccum <= -120) {
                        root.wheelAccum = 0
                        root.goNextPage()
                    } else if (root.wheelAccum >= 120) {
                        root.wheelAccum = 0
                        root.goPrevPage()
                    }
                    event.accepted = true
                }
            }

            // Single Page Zoomable Mode
            Flickable {
                id: singleFlick
                anchors.fill: parent
                visible: root.isSingle && root.currentFullUrl.length > 0
                interactive: libraryStore.zoomScale > 1.02
                boundsBehavior: Flickable.StopAtBounds
                clip: true

                readonly property real fitWidth: {
                    if (pageImage.implicitWidth <= 0 || pageImage.implicitHeight <= 0)
                        return Math.max(1, width - 32)
                    const availW = Math.max(100, width - 32)
                    const availH = Math.max(100, height - 32)
                    const ratio = pageImage.implicitWidth / pageImage.implicitHeight
                    return (availW / availH > ratio) ? (availH * ratio) : availW
                }
                readonly property real fitHeight: {
                    if (pageImage.implicitWidth <= 0 || pageImage.implicitHeight <= 0)
                        return Math.max(1, height - 32)
                    const availW = Math.max(100, width - 32)
                    const availH = Math.max(100, height - 32)
                    const ratio = pageImage.implicitWidth / pageImage.implicitHeight
                    return (availW / availH > ratio) ? availH : (availW / ratio)
                }

                readonly property real scaledW: fitWidth * libraryStore.zoomScale
                readonly property real scaledH: fitHeight * libraryStore.zoomScale

                contentWidth: Math.max(width, scaledW)
                contentHeight: Math.max(height, scaledH)

                Item {
                    id: singleContent
                    width: singleFlick.contentWidth
                    height: singleFlick.contentHeight

                    Image {
                        id: pageImage
                        anchors.centerIn: parent
                        width: singleFlick.scaledW
                        height: singleFlick.scaledH
                        source: root.isSingle ? root.currentFullUrl : ""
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
                        onActiveScaleChanged: {
                            const pos = centroid.position
                            root.zoomAround(startScale * activeScale,
                                            pos.x - singleFlick.contentX,
                                            pos.y - singleFlick.contentY)
                        }
                    }

                    WheelHandler {
                        id: ctrlWheel
                        acceptedModifiers: Qt.ControlModifier
                        onWheel: function(event) {
                            const pos = ctrlWheel.point.position
                            root.zoomAround(
                                libraryStore.computeWheelZoomScale(libraryStore.zoomScale, event.angleDelta.y),
                                pos.x - singleFlick.contentX,
                                pos.y - singleFlick.contentY)
                            event.accepted = true
                        }
                    }

                    TapHandler {
                        onDoubleTapped: function(eventPoint) {
                            const pos = eventPoint.position
                            root.zoomAround(libraryStore.zoomScale > 1.15 ? 1.0 : 2.0,
                                            pos.x - singleFlick.contentX,
                                            pos.y - singleFlick.contentY)
                        }
                        onSingleTapped: {
                            keyScope.forceActiveFocus()
                            if (libraryStore.fullScreenPresentation) {
                                root.hudVisible = !root.hudVisible
                                if (root.hudVisible) hudHideTimer.restart()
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
                                const dx = centroid.position.x - dragStartX
                                const dy = centroid.position.y - dragStartY
                                const dir = libraryStore.computeSwipePageTurnDirection(dx, dy, libraryStore.zoomScale)
                                // dir: +1 means swiped left (content moves left)
                                if (dir > 0) root.goRight()
                                else if (dir < 0) root.goLeft()
                            }
                        }
                    }
                }
            }

            // Two-page Spread Mode
            Item {
                id: twoPageView
                anchors.fill: parent
                anchors.margins: 16
                anchors.topMargin: 60
                anchors.bottomMargin: 50
                visible: root.isTwoPage

                readonly property bool singleSpread: root.spreadStart === root.spreadEnd
                readonly property string firstUrl: root.isTwoPage ? root.pageUrlAt(root.spreadStart) : ""
                readonly property string secondUrl: (root.isTwoPage && !singleSpread) ? root.pageUrlAt(root.spreadEnd) : ""

                Row {
                    anchors.centerIn: parent
                    spacing: 0
                    layoutDirection: root.isRtl ? Qt.RightToLeft : Qt.LeftToRight

                    Image {
                        width: twoPageView.singleSpread ? twoPageView.width : twoPageView.width / 2
                        height: twoPageView.height
                        source: twoPageView.firstUrl
                        fillMode: Image.PreserveAspectFit
                        horizontalAlignment: twoPageView.singleSpread ? Image.AlignHCenter
                            : (root.isRtl ? Image.AlignLeft : Image.AlignRight)
                        asynchronous: true
                        smooth: true
                        mipmap: true
                        sourceSize.height: Math.ceil(twoPageView.height * Screen.devicePixelRatio)
                    }
                    Image {
                        visible: !twoPageView.singleSpread
                        width: twoPageView.width / 2
                        height: twoPageView.height
                        source: twoPageView.secondUrl
                        fillMode: Image.PreserveAspectFit
                        horizontalAlignment: root.isRtl ? Image.AlignRight : Image.AlignLeft
                        asynchronous: true
                        smooth: true
                        mipmap: true
                        sourceSize.height: Math.ceil(twoPageView.height * Screen.devicePixelRatio)
                    }
                }

                TapHandler {
                    onSingleTapped: function(eventPoint) {
                        keyScope.forceActiveFocus()
                        if (libraryStore.fullScreenPresentation) {
                            root.hudVisible = !root.hudVisible
                        } else if (eventPoint.position.x < twoPageView.width * 0.3) {
                            root.goLeft()
                        } else if (eventPoint.position.x > twoPageView.width * 0.7) {
                            root.goRight()
                        }
                    }
                }

                DragHandler {
                    target: null
                    property real dragStartX: 0
                    property real dragStartY: 0
                    onActiveChanged: {
                        if (active) {
                            dragStartX = centroid.position.x
                            dragStartY = centroid.position.y
                        } else {
                            const dir = libraryStore.computeSwipePageTurnDirection(
                                centroid.position.x - dragStartX, centroid.position.y - dragStartY, 1.0)
                            if (dir > 0) root.goRight()
                            else if (dir < 0) root.goLeft()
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
                visible: root.isVertical
                model: root.isVertical ? libraryStore.selectedPagesModel : null
                spacing: 16
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                cacheBuffer: Math.max(0, height)

                property int lastReportedIndex: -1

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }

                onContentYChanged: {
                    if (!visible || count === 0) return
                    const idx = indexAt(width / 2, contentY + height / 3)
                    if (idx >= 0 && idx !== lastReportedIndex) {
                        lastReportedIndex = idx
                        libraryStore.syncCurrentPageFromScroll(idx)
                    }
                }

                delegate: Item {
                    id: vDelegate
                    required property int index
                    required property string fullUrl
                    required property int pixelWidth
                    required property int pixelHeight
                    width: verticalList.width
                    readonly property real aspect: (vDelegate.pixelWidth > 0 && vDelegate.pixelHeight > 0)
                        ? (vDelegate.pixelHeight / vDelegate.pixelWidth)
                        : (vImage.implicitWidth > 0 ? (vImage.implicitHeight / vImage.implicitWidth) : 1.35)
                    readonly property real targetW: Math.min(verticalList.width - 48, 980) * libraryStore.zoomScale
                    height: targetW * aspect + 26

                    Column {
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 4

                        Image {
                            id: vImage
                            width: vDelegate.targetW
                            height: vDelegate.targetW * vDelegate.aspect
                            source: vDelegate.fullUrl
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                            smooth: true
                            mipmap: false
                            sourceSize.width: Math.min(4096, Math.ceil(Math.min(verticalList.width - 48, 980) * Screen.devicePixelRatio * Math.min(2.0, Math.max(1.0, libraryStore.zoomScale))))
                        }

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: (vDelegate.index + 1) + " / " + root.pageCount
                            font.pixelSize: 11
                            color: FolioTheme.onSurfaceVariant
                        }
                    }

                    TapHandler {
                        onTapped: keyScope.forceActiveFocus()
                    }
                }
            }

            // Left Edge Button
            Rectangle {
                id: leftEdgeBtn
                readonly property bool canGo: root.isRtl
                    ? (root.isTwoPage ? (root.spreadStart === 0 ? root.pageCount > 1 : root.spreadStart + 2 < root.pageCount) : root.pageIndex + 1 < root.pageCount)
                    : (root.isTwoPage ? root.spreadStart > 0 : root.pageIndex > 0)
                visible: !root.isVertical && canGo && root.hudVisible
                anchors.left: parent.left
                anchors.leftMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                width: 40
                height: 40
                radius: 20
                color: prevPageMa.containsMouse ? FolioTheme.surfaceContainerHigh : Qt.rgba(FolioTheme.surfaceContainerLow.r, FolioTheme.surfaceContainerLow.g, FolioTheme.surfaceContainerLow.b, 0.88)
                border.width: 1
                border.color: FolioTheme.outlineVariant

                HoverHandler { id: prevEdgeHover }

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
                    onClicked: root.goLeft()
                }
            }

            // Right Edge Button
            Rectangle {
                id: rightEdgeBtn
                readonly property bool canGo: root.isRtl
                    ? (root.isTwoPage ? root.spreadStart > 0 : root.pageIndex > 0)
                    : (root.isTwoPage ? (root.spreadStart === 0 ? root.pageCount > 1 : root.spreadStart + 2 < root.pageCount) : root.pageIndex + 1 < root.pageCount)
                visible: !root.isVertical && canGo && root.hudVisible
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                width: 40
                height: 40
                radius: 20
                color: nextPageMa.containsMouse ? FolioTheme.surfaceContainerHigh : Qt.rgba(FolioTheme.surfaceContainerLow.r, FolioTheme.surfaceContainerLow.g, FolioTheme.surfaceContainerLow.b, 0.88)
                border.width: 1
                border.color: FolioTheme.outlineVariant

                HoverHandler { id: nextEdgeHover }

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
                    onClicked: root.goRight()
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

                HoverHandler { id: topHudHover }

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
                        spacing: 4

                        FolioIconButton {
                            iconName: "arrow_back"
                            iconSize: 18
                            buttonSize: 28
                            toolTipText: "ギャラリーに戻る (Esc)"
                            onClicked: {
                                libraryStore.fullScreenPresentation = false
                                libraryStore.closeArtwork()
                            }
                        }

                        FolioIconButton {
                            iconName: "chevron_left"
                            iconSize: 18
                            buttonSize: 26
                            enabled: libraryStore.canGoPrevArtwork
                            toolTipText: "前の作品 ([)"
                            onClicked: libraryStore.openAdjacentArtwork(-1)
                        }

                        FolioIconButton {
                            iconName: "chevron_right"
                            iconSize: 18
                            buttonSize: 26
                            enabled: libraryStore.canGoNextArtwork
                            toolTipText: "次の作品 (])"
                            onClicked: libraryStore.openAdjacentArtwork(1)
                        }

                        Text {
                            text: (root.art && root.art.displayTitle) ? root.art.displayTitle : ""
                            font.pixelSize: 13
                            font.weight: Font.Medium
                            color: FolioTheme.onSurface
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            Layout.maximumWidth: 220
                            Layout.leftMargin: 4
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
                            text: root.isTwoPage && root.spreadEnd !== root.spreadStart
                                ? ((root.spreadStart + 1) + "-" + (root.spreadEnd + 1) + "/" + root.pageCount)
                                : ((root.pageIndex + 1) + "/" + root.pageCount)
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

                        FolioIconButton {
                            iconName: "star"
                            filled: !!(root.art && root.art.isFavorite)
                            iconSize: 18
                            buttonSize: 30
                            iconColor: (root.art && root.art.isFavorite) ? FolioTheme.favoriteStar : FolioTheme.onSurface
                            toolTipText: "お気に入り"
                            onClicked: if (root.artId.length > 0) libraryStore.toggleFavorite(root.artId)
                        }

                        // Layout mode menu
                        FolioPillButton {
                            visible: root.pageCount > 1
                            anchors.verticalCenter: parent.verticalCenter
                            buttonHeight: 28
                            cornerRadius: 14
                            sidePadding: 8
                            containerColor: "transparent"
                            borderColor: "transparent"
                            text: root.isVertical ? "縦読み" : (root.isTwoPage ? "見開き" : "単ページ")
                            toolTipText: "表示形式を切り替え"
                            onClicked: layoutMenu.popup()

                            Menu {
                                id: layoutMenu
                                MenuItem {
                                    text: "単ページ"
                                    checkable: true
                                    checked: root.layoutMode === "singlePage"
                                    onTriggered: { libraryStore.viewerLayoutMode = "singlePage"; checked = Qt.binding(function() { return root.layoutMode === "singlePage" }) }
                                }
                                MenuItem {
                                    text: "見開き"
                                    checkable: true
                                    checked: root.layoutMode === "twoPage"
                                    onTriggered: { libraryStore.viewerLayoutMode = "twoPage"; checked = Qt.binding(function() { return root.layoutMode === "twoPage" }) }
                                }
                                MenuItem {
                                    text: "縦読み"
                                    checkable: true
                                    checked: root.layoutMode === "verticalScroll"
                                    onTriggered: { libraryStore.viewerLayoutMode = "verticalScroll"; checked = Qt.binding(function() { return root.layoutMode === "verticalScroll" }) }
                                }
                                MenuSeparator {}
                                MenuItem {
                                    text: "右綴じ（右から左へ読む）"
                                    checkable: true
                                    checked: root.isRtl
                                    onTriggered: {
                                        libraryStore.viewerReadingDirection = root.isRtl ? "ltr" : "rtl"
                                        checked = Qt.binding(function() { return root.isRtl })
                                    }
                                }
                            }
                        }

                        FolioIconButton {
                            visible: !root.isTwoPage
                            anchors.verticalCenter: parent.verticalCenter
                            iconName: "remove"
                            iconSize: 16
                            buttonSize: 28
                            toolTipText: "縮小 (Ctrl+-)"
                            onClicked: root.zoomOutCentered()
                        }

                        FolioPillButton {
                            visible: !root.isTwoPage
                            anchors.verticalCenter: parent.verticalCenter
                            buttonHeight: 28
                            cornerRadius: 14
                            sidePadding: 6
                            containerColor: "transparent"
                            borderColor: "transparent"
                            text: Math.round(libraryStore.zoomScale * 100) + "%"
                            toolTipText: "画面に合わせる (0 / Ctrl+0)"
                            onClicked: root.resetZoomCentered()
                        }

                        FolioIconButton {
                            visible: !root.isTwoPage
                            anchors.verticalCenter: parent.verticalCenter
                            iconName: "add"
                            iconSize: 16
                            buttonSize: 28
                            toolTipText: "拡大 (Ctrl++)"
                            onClicked: root.zoomInCentered()
                        }

                        FolioIconButton {
                            iconName: "filter_none"
                            iconSize: 16
                            buttonSize: 30
                            enabled: !!(root.art && root.art.canFindSimilar)
                            toolTipText: "似たイラストを探す"
                            onClicked: libraryStore.findSimilarArtworks(root.artId)
                        }

                        FolioIconButton {
                            iconName: libraryStore.fullScreenPresentation ? "fullscreen_exit" : "fullscreen"
                            iconSize: 18
                            buttonSize: 30
                            toolTipText: libraryStore.fullScreenPresentation ? "フルスクリーン解除 (F)" : "フルスクリーン表示 (F)"
                            onClicked: libraryStore.fullScreenPresentation = !libraryStore.fullScreenPresentation
                        }

                        FolioIconButton {
                            visible: !libraryStore.fullScreenPresentation
                            iconName: "dock_to_right"
                            iconSize: 17
                            buttonSize: 30
                            checkable: true
                            checked: libraryStore.inspectorVisible
                            toolTipText: "インスペクタ表示切り替え (I)"
                            onClicked: libraryStore.inspectorVisible = !libraryStore.inspectorVisible
                        }
                    }
                }
            }

            // Bottom Page Dots / Counter Pill
            Rectangle {
                visible: root.pageCount > 1 && !root.isVertical && root.hudVisible
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 14
                anchors.horizontalCenter: parent.horizontalCenter
                height: 28
                width: pageDotsRow.implicitWidth + 20
                radius: 14
                color: Qt.rgba(FolioTheme.surfaceContainerLow.r, FolioTheme.surfaceContainerLow.g, FolioTheme.surfaceContainerLow.b, 0.90)
                border.width: 1
                border.color: FolioTheme.outlineVariant

                HoverHandler { id: bottomHudHover }

                Row {
                    id: pageDotsRow
                    anchors.centerIn: parent
                    spacing: 6
                    layoutDirection: root.isRtl ? Qt.RightToLeft : Qt.LeftToRight

                    Repeater {
                        model: root.pageCount <= 18 ? root.pageCount : 0
                        delegate: Rectangle {
                            id: dot
                            required property int index
                            readonly property bool active: root.isTwoPage
                                ? (dot.index >= root.spreadStart && dot.index <= root.spreadEnd)
                                : dot.index === root.pageIndex
                            width: active ? 16 : 6
                            height: 6
                            radius: 3
                            anchors.verticalCenter: parent.verticalCenter
                            color: active ? FolioTheme.onSurface : FolioTheme.outlineVariant

                            MouseArea {
                                anchors.fill: parent
                                anchors.margins: -3
                                cursorShape: Qt.PointingHandCursor
                                onClicked: libraryStore.jumpToPage(dot.index)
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

            // Background indexing indicator (viewer has no status bar)
            Rectangle {
                visible: libraryStore.isIndexingInBackground && root.hudVisible && !libraryStore.fullScreenPresentation
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.margins: 14
                height: 26
                width: idxRow.implicitWidth + 18
                radius: 13
                color: Qt.rgba(FolioTheme.surfaceContainerLow.r, FolioTheme.surfaceContainerLow.g, FolioTheme.surfaceContainerLow.b, 0.90)
                border.width: 1
                border.color: FolioTheme.outlineVariant

                Row {
                    id: idxRow
                    anchors.centerIn: parent
                    spacing: 6
                    BusyIndicator {
                        running: parent.visible
                        width: 12
                        height: 12
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        text: "解析中 " + libraryStore.indexingCompleted + "/" + libraryStore.indexingTotal
                        font.pixelSize: 10
                        color: FolioTheme.onSurfaceVariant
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
                    if (drop.hasUrls && root.artId.length > 0) {
                        libraryStore.appendPagesFromUrls(drop.urls, root.artId)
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
            onExitFocusRequested: root.focusViewer()
        }
    }
}
