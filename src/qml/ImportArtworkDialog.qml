import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    title: "作品を取り込む"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 48 : 680, 680)
    height: Math.min(parent ? parent.height - 48 : 640, 660)
    padding: 0
    closePolicy: Dialog.CloseOnEscape

    signal addMoreFilesRequested()

    property bool importAsSingle: true
    property string draftTitle: ""
    property string draftArtist: ""
    property string draftWorkKind: "original"
    property string draftMediaKind: "illustration"
    property string draftSeries: ""
    property var draftCharacters: []
    property var draftTags: []
    property string draftSourceUrl: ""
    property string draftSourceLabel: ""
    property string draftNote: ""

    function resetDraftsFromPending() {
        importAsSingle = libraryStore.pendingImportPaths.length > 1
        draftTitle = libraryStore.pendingImportTitle || ""
        draftArtist = libraryStore.pendingImportArtist || ""
        draftWorkKind = libraryStore.pendingImportWorkKind || "original"
        draftMediaKind = libraryStore.pendingImportMediaKind || "illustration"
        draftSeries = ""
        draftCharacters = []
        draftTags = libraryStore.pendingImportTags ? libraryStore.pendingImportTags.slice() : []
        draftSourceUrl = libraryStore.pendingImportSourceUrl || ""
        draftSourceLabel = libraryStore.pendingImportSourceLabel || ""
        draftNote = libraryStore.pendingImportNote || ""
    }

    onOpened: resetDraftsFromPending()

    Connections {
        target: libraryStore
        function onPendingImportChanged() {
            if (root.visible && libraryStore.pendingImportPaths.length === 0) {
                root.close()
            }
        }
    }

    background: Rectangle {
        radius: 16
        color: FolioTheme.surfaceContainerLow
        border.width: 1
        border.color: FolioTheme.outlineVariant
    }

    contentItem: ColumnLayout {
        spacing: 0

        // Header
        Rectangle {
            Layout.fillWidth: true
            height: 52
            color: "transparent"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 14
                spacing: 8

                Text {
                    text: "作品を取り込む (" + libraryStore.pendingImportPaths.length + " 枚)"
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    color: FolioTheme.onSurface
                    Layout.fillWidth: true
                }

                Rectangle {
                    height: 30
                    width: addFileRow.implicitWidth + 16
                    radius: 15
                    color: addFileMa.containsMouse ? FolioTheme.surfaceContainerHigh : FolioTheme.surfaceContainer
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    Row {
                        id: addFileRow
                        anchors.centerIn: parent
                        spacing: 4
                        MaterialIcon {
                            iconName: "add"
                            iconSize: 15
                            color: FolioTheme.onSurface
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            text: "画像を追加"
                            font.pixelSize: 12
                            color: FolioTheme.onSurface
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    MouseArea {
                        id: addFileMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.addMoreFilesRequested()
                    }
                }

                Rectangle {
                    width: 30
                    height: 30
                    radius: 15
                    color: closeDlgMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                    MaterialIcon {
                        anchors.centerIn: parent
                        iconName: "close"
                        iconSize: 18
                        color: FolioTheme.onSurfaceVariant
                    }
                    MouseArea {
                        id: closeDlgMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            libraryStore.clearPendingImport()
                            root.reject()
                        }
                    }
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: FolioTheme.outlineVariant
            }
        }

        // Scrollable Body
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: formColumn.implicitHeight + 32
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: formColumn
                width: parent.width - 40
                x: 20
                y: 16
                spacing: 12

                // Preview strip
                Flickable {
                    Layout.fillWidth: true
                    height: 110
                    contentWidth: previewRow.implicitWidth
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds

                    Row {
                        id: previewRow
                        spacing: 10
                        Repeater {
                            model: libraryStore.pendingImportPaths
                            delegate: Rectangle {
                                required property string modelData
                                required property int index
                                width: 96
                                height: 104
                                radius: 8
                                color: FolioTheme.surfaceContainerLowest
                                border.width: 1
                                border.color: index === 0 ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                                clip: true

                                Image {
                                    anchors.fill: parent
                                    anchors.margins: 2
                                    source: libraryStore.pendingImportThumbUrl(modelData)
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                }

                                // Page index pill
                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.top: parent.top
                                    anchors.margins: 4
                                    height: 18
                                    width: pgBadge.implicitWidth + 8
                                    radius: 4
                                    color: Qt.rgba(0, 0, 0, 0.65)
                                    Text {
                                        id: pgBadge
                                        anchors.centerIn: parent
                                        text: String(index + 1)
                                        font.pixelSize: 10
                                        color: "#FFFFFF"
                                    }
                                }

                                // Reorder / Remove controls
                                Row {
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    anchors.margins: 4
                                    spacing: 3

                                    Rectangle {
                                        visible: index > 0
                                        width: 20
                                        height: 20
                                        radius: 10
                                        color: Qt.rgba(0, 0, 0, 0.65)
                                        MaterialIcon {
                                            anchors.centerIn: parent
                                            iconName: "chevron_left"
                                            iconSize: 14
                                            color: "#FFFFFF"
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: libraryStore.movePendingImport(index, -1)
                                        }
                                    }

                                    Rectangle {
                                        visible: index + 1 < libraryStore.pendingImportPaths.length
                                        width: 20
                                        height: 20
                                        radius: 10
                                        color: Qt.rgba(0, 0, 0, 0.65)
                                        MaterialIcon {
                                            anchors.centerIn: parent
                                            iconName: "chevron_right"
                                            iconSize: 14
                                            color: "#FFFFFF"
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: libraryStore.movePendingImport(index, 1)
                                        }
                                    }

                                    Rectangle {
                                        width: 20
                                        height: 20
                                        radius: 10
                                        color: Qt.rgba(0, 0, 0, 0.65)
                                        MaterialIcon {
                                            anchors.centerIn: parent
                                            iconName: "close"
                                            iconSize: 13
                                            color: "#FFFFFF"
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: libraryStore.removePendingImportAt(index)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Multi-file import mode selector
                Rectangle {
                    visible: libraryStore.pendingImportPaths.length > 1
                    Layout.fillWidth: true
                    height: 40
                    radius: 8
                    color: FolioTheme.surfaceContainer
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 4
                        spacing: 4

                        Repeater {
                            model: [
                                { single: true, label: "複数ページを 1 つの作品としてまとめる" },
                                { single: false, label: "1 枚ずつ別々の作品として取り込む" }
                            ]
                            delegate: Rectangle {
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                radius: 6
                                readonly property bool active: root.importAsSingle === modelData.single
                                color: active ? FolioTheme.surfaceContainerLowest : "transparent"
                                border.width: active ? 1 : 0
                                border.color: FolioTheme.outlineVariant

                                Text {
                                    anchors.centerIn: parent
                                    text: modelData.label
                                    font.pixelSize: 12
                                    font.weight: active ? Font.Medium : Font.Normal
                                    color: active ? FolioTheme.onSurface : FolioTheme.onSurfaceVariant
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.importAsSingle = modelData.single
                                }
                            }
                        }
                    }
                }

                // Title & Artist
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            text: root.importAsSingle || libraryStore.pendingImportPaths.length <= 1 ? "タイトル" : "共通タイトル（空欄でファイル名）"
                            font.pixelSize: 12
                            color: FolioTheme.onSurfaceVariant
                        }
                        TextField {
                            Layout.fillWidth: true
                            text: root.draftTitle
                            onTextChanged: root.draftTitle = text
                            placeholderText: "作品タイトル"
                            font.pixelSize: 13
                            selectByMouse: true
                            background: Rectangle {
                                radius: 8
                                color: FolioTheme.surfaceContainerLowest
                                border.width: parent.activeFocus ? 1.5 : 1
                                border.color: parent.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            text: "作者"
                            font.pixelSize: 12
                            color: FolioTheme.onSurfaceVariant
                        }
                        TextField {
                            id: impArtistField
                            Layout.fillWidth: true
                            text: root.draftArtist
                            onTextChanged: root.draftArtist = text
                            placeholderText: "作者名"
                            font.pixelSize: 13
                            selectByMouse: true
                            background: Rectangle {
                                radius: 8
                                color: FolioTheme.surfaceContainerLowest
                                border.width: parent.activeFocus ? 1.5 : 1
                                border.color: parent.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                            }
                        }
                    }
                }

                SingleValueSuggestionsRow {
                    Layout.fillWidth: true
                    suggestionKind: "artist"
                    query: root.draftArtist
                    currentValue: root.draftArtist
                    onSelected: function(v) { root.draftArtist = v }
                }

                // WorkKind & MediaKind
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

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
                                spacing: 3
                                Repeater {
                                    model: [
                                        { k: "original", l: "オリジナル" },
                                        { k: "derivative", l: "二次創作" }
                                    ]
                                    delegate: Rectangle {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        radius: 6
                                        readonly property bool active: root.draftWorkKind === modelData.k
                                        color: active ? FolioTheme.surfaceContainerLowest : "transparent"
                                        Text {
                                            anchors.centerIn: parent
                                            text: modelData.l
                                            font.pixelSize: 12
                                            color: active ? FolioTheme.onSurface : FolioTheme.onSurfaceVariant
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: root.draftWorkKind = modelData.k
                                        }
                                    }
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
                                spacing: 3
                                Repeater {
                                    model: [
                                        { k: "illustration", l: "イラスト" },
                                        { k: "manga", l: "漫画" }
                                    ]
                                    delegate: Rectangle {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        radius: 6
                                        readonly property bool active: root.draftMediaKind === modelData.k
                                        color: active ? FolioTheme.surfaceContainerLowest : "transparent"
                                        Text {
                                            anchors.centerIn: parent
                                            text: modelData.l
                                            font.pixelSize: 12
                                            color: active ? FolioTheme.onSurface : FolioTheme.onSurfaceVariant
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: root.draftMediaKind = modelData.k
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Series
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Text {
                        text: "原作・シリーズ"
                        font.pixelSize: 12
                        color: FolioTheme.onSurfaceVariant
                    }
                    TextField {
                        Layout.fillWidth: true
                        text: root.draftSeries
                        onTextChanged: root.draftSeries = text
                        placeholderText: "原作名 / シリーズ名"
                        font.pixelSize: 13
                        selectByMouse: true
                        background: Rectangle {
                            radius: 8
                            color: FolioTheme.surfaceContainerLowest
                            border.width: parent.activeFocus ? 1.5 : 1
                            border.color: parent.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                        }
                    }
                    SingleValueSuggestionsRow {
                        Layout.fillWidth: true
                        suggestionKind: "series"
                        query: root.draftSeries
                        currentValue: root.draftSeries
                        onSelected: function(v) { root.draftSeries = v }
                    }
                }

                // Characters
                ChipTokenEditor {
                    Layout.fillWidth: true
                    title: "キャラクター"
                    placeholder: "キャラクター名を入力して Enter..."
                    suggestionKind: "character"
                    items: root.draftCharacters
                    onAddRequested: function(token) {
                        var list = root.draftCharacters.slice()
                        if (list.indexOf(token) < 0) {
                            list.push(token)
                            root.draftCharacters = list
                        }
                    }
                    onRemoveRequested: function(token) {
                        root.draftCharacters = root.draftCharacters.filter(function(t) { return t !== token })
                    }
                }

                // Tags
                ChipTokenEditor {
                    Layout.fillWidth: true
                    title: "タグ"
                    placeholder: "タグを入力して Enter..."
                    suggestionKind: "tag"
                    items: root.draftTags
                    onAddRequested: function(token) {
                        var list = root.draftTags.slice()
                        if (list.indexOf(token) < 0) {
                            list.push(token)
                            root.draftTags = list
                        }
                    }
                    onRemoveRequested: function(token) {
                        root.draftTags = root.draftTags.filter(function(t) { return t !== token })
                    }
                }

                // Source URL & Label
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            text: "出典 URL"
                            font.pixelSize: 12
                            color: FolioTheme.onSurfaceVariant
                        }
                        TextField {
                            Layout.fillWidth: true
                            text: root.draftSourceUrl
                            onTextChanged: root.draftSourceUrl = text
                            placeholderText: "https://..."
                            font.pixelSize: 12
                            selectByMouse: true
                            background: Rectangle {
                                radius: 8
                                color: FolioTheme.surfaceContainerLowest
                                border.width: parent.activeFocus ? 1.5 : 1
                                border.color: parent.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.preferredWidth: 180
                        spacing: 4
                        Text {
                            text: "出典ラベル"
                            font.pixelSize: 12
                            color: FolioTheme.onSurfaceVariant
                        }
                        TextField {
                            Layout.fillWidth: true
                            text: root.draftSourceLabel
                            onTextChanged: root.draftSourceLabel = text
                            placeholderText: "例: X, pixiv"
                            font.pixelSize: 12
                            selectByMouse: true
                            background: Rectangle {
                                radius: 8
                                color: FolioTheme.surfaceContainerLowest
                                border.width: parent.activeFocus ? 1.5 : 1
                                border.color: parent.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                            }
                        }
                    }
                }

                // Note
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Text {
                        text: "メモ"
                        font.pixelSize: 12
                        color: FolioTheme.onSurfaceVariant
                    }
                    TextArea {
                        Layout.fillWidth: true
                        Layout.minimumHeight: 70
                        text: root.draftNote
                        onTextChanged: root.draftNote = text
                        placeholderText: "補足メモ..."
                        font.pixelSize: 12
                        wrapMode: TextArea.Wrap
                        selectByMouse: true
                        background: Rectangle {
                            radius: 8
                            color: FolioTheme.surfaceContainerLowest
                            border.width: parent.activeFocus ? 1.5 : 1
                            border.color: parent.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                        }
                    }
                }
            }
        }

        // Footer
        Rectangle {
            Layout.fillWidth: true
            height: 58
            color: FolioTheme.surfaceContainer

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 1
                color: FolioTheme.outlineVariant
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                spacing: 10

                Item { Layout.fillWidth: true }

                Button {
                    text: "キャンセル"
                    onClicked: {
                        libraryStore.clearPendingImport()
                        root.reject()
                    }
                }

                Button {
                    highlighted: true
                    text: "ライブラリに保存"
                    enabled: libraryStore.pendingImportPaths.length > 0
                    onClicked: {
                        var ok = libraryStore.commitPendingImport(
                            root.importAsSingle,
                            root.draftTitle,
                            root.draftArtist,
                            root.draftWorkKind,
                            root.draftMediaKind,
                            root.draftSeries,
                            root.draftCharacters,
                            root.draftTags,
                            root.draftSourceUrl,
                            root.draftSourceLabel,
                            root.draftNote)
                        if (ok) root.accept()
                    }
                }
            }
        }
    }
}
