pragma ComponentBehavior: Bound

import QtQuick

Item {
    id: root
    property string suggestionKind: "artist" // "artist" | "series"
    property string query: ""
    property string currentValue: ""
    signal selected(string value)

    readonly property var items: (typeof libraryStore !== "undefined" && libraryStore)
        ? libraryStore.suggestSingleValue(root.suggestionKind, root.query, root.currentValue)
        : []

    visible: items.length > 0
    implicitHeight: visible ? rowFlick.height : 0

    Flickable {
        id: rowFlick
        width: parent.width
        height: 28
        contentWidth: chipRow.implicitWidth
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Row {
            id: chipRow
            spacing: 6
            Repeater {
                model: root.items
                delegate: Rectangle {
                    id: sugChip
                    required property string modelData
                    height: 24
                    width: lbl.implicitWidth + 16
                    radius: 12
                    color: ma.containsMouse ? FolioTheme.surfaceContainerHigh : FolioTheme.surfaceContainer
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    Text {
                        id: lbl
                        anchors.centerIn: parent
                        text: "+ " + sugChip.modelData
                        font.pixelSize: 11
                        color: FolioTheme.onSurfaceVariant
                    }

                    MouseArea {
                        id: ma
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.selected(sugChip.modelData)
                    }
                }
            }
        }
    }
}
