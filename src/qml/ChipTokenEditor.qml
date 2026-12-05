import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    property string title: ""
    property string placeholder: ""
    property string suggestionKind: "tag" // "tag" | "character"
    property var items: []
    property bool allowSelectFilter: false

    signal addRequested(string token)
    signal removeRequested(string token)
    signal selectRequested(string token)

    spacing: 6

    property string draftText: ""

    readonly property var suggestions: (typeof libraryStore !== "undefined" && libraryStore)
        ? libraryStore.suggestTokenItems(suggestionKind, draftText, items)
        : []

    function commitDraft() {
        var raw = draftText
        var parts = raw.split(/[,、]/)
        for (var i = 0; i < parts.length; ++i) {
            var token = parts[i].trim()
            if (token.length > 0) {
                root.addRequested(token)
            }
        }
        draftText = ""
        inputField.text = ""
    }

    Text {
        visible: root.title.length > 0
        text: root.title
        font.pixelSize: 12
        color: FolioTheme.onSurfaceVariant
    }

    Flow {
        Layout.fillWidth: true
        spacing: 6
        visible: root.items && root.items.length > 0

        Repeater {
            model: root.items
            delegate: Rectangle {
                required property string modelData
                height: 26
                width: chipInner.implicitWidth + 14
                radius: 13
                color: chipHover.containsMouse ? FolioTheme.surfaceContainerHigh : FolioTheme.surfaceContainer
                border.width: 1
                border.color: FolioTheme.outlineVariant

                Row {
                    id: chipInner
                    anchors.centerIn: parent
                    spacing: 4

                    Text {
                        id: chipText
                        text: modelData
                        font.pixelSize: 12
                        color: FolioTheme.onSurface
                        anchors.verticalCenter: parent.verticalCenter

                        MouseArea {
                            id: chipHover
                            anchors.fill: parent
                            hoverEnabled: true
                            enabled: root.allowSelectFilter
                            cursorShape: root.allowSelectFilter ? Qt.PointingHandCursor : Qt.ArrowCursor
                            onClicked: root.selectRequested(modelData)
                        }
                    }

                    Rectangle {
                        width: 16
                        height: 16
                        radius: 8
                        anchors.verticalCenter: parent.verticalCenter
                        color: removeMa.containsMouse ? FolioTheme.pressedOverlay : "transparent"

                        MaterialIcon {
                            anchors.centerIn: parent
                            iconName: "close"
                            iconSize: 13
                            color: FolioTheme.onSurfaceVariant
                        }

                        MouseArea {
                            id: removeMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.removeRequested(modelData)
                        }
                    }
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6

        TextField {
            id: inputField
            Layout.fillWidth: true
            placeholderText: root.placeholder
            font.pixelSize: 13
            color: FolioTheme.onSurface
            placeholderTextColor: FolioTheme.onSurfaceVariant
            background: Rectangle {
                implicitHeight: 34
                radius: FolioTheme.radiusSmall
                color: FolioTheme.surfaceContainerLowest
                border.width: inputField.activeFocus ? 1.5 : 1
                border.color: inputField.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
            }
            onTextChanged: {
                root.draftText = text
                if (text.indexOf(",") >= 0 || text.indexOf("、") >= 0) {
                    var lastIdx = Math.max(text.lastIndexOf(","), text.lastIndexOf("、"))
                    var before = text.slice(0, lastIdx)
                    var after = text.slice(lastIdx + 1)
                    var parts = before.split(/[,、]/)
                    for (var i = 0; i < parts.length; ++i) {
                        var tok = parts[i].trim()
                        if (tok.length > 0) root.addRequested(tok)
                    }
                    text = after.replace(/^\s+/, "")
                    root.draftText = text
                }
            }
            onAccepted: root.commitDraft()
        }

        Button {
            text: "追加"
            enabled: root.draftText.trim().length > 0
            implicitHeight: 34
            onClicked: root.commitDraft()
        }
    }

    Flickable {
        Layout.fillWidth: true
        height: visible ? 26 : 0
        visible: root.suggestions.length > 0
        contentWidth: sugRow.implicitWidth
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Row {
            id: sugRow
            spacing: 6
            Repeater {
                model: root.suggestions
                delegate: Rectangle {
                    required property string modelData
                    height: 24
                    width: sugLbl.implicitWidth + 14
                    radius: 12
                    color: sugMa.containsMouse ? FolioTheme.surfaceContainerHigh : FolioTheme.surfaceContainerLow
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    Text {
                        id: sugLbl
                        anchors.centerIn: parent
                        text: "+ " + modelData
                        font.pixelSize: 11
                        color: FolioTheme.onSurfaceVariant
                    }

                    MouseArea {
                        id: sugMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.addRequested(modelData)
                            var remaining = libraryStore.stripActiveQuery(root.draftText)
                            inputField.text = remaining
                            root.draftText = remaining
                        }
                    }
                }
            }
        }
    }
}
