pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    header: null
    footer: null
    modal: true
    anchors.centerIn: Overlay.overlay
    width: 440
    padding: 20

    property string heading: ""
    property string message: ""
    property string confirmText: "OK"
    property bool destructive: false

    background: Rectangle {
        radius: 16
        color: FolioTheme.surfaceContainerLow
        border.width: 1
        border.color: FolioTheme.outlineVariant
    }

    contentItem: ColumnLayout {
        spacing: 14

        Text {
            Layout.fillWidth: true
            text: root.heading
            font.pixelSize: 15
            font.weight: Font.DemiBold
            color: FolioTheme.onSurface
            wrapMode: Text.WordWrap
        }

        Text {
            Layout.fillWidth: true
            Layout.preferredWidth: 400
            text: root.message
            font.pixelSize: 12
            color: FolioTheme.onSurfaceVariant
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }
            Button {
                text: "キャンセル"
                onClicked: root.reject()
            }
            Button {
                text: root.confirmText
                highlighted: !root.destructive
                palette.buttonText: root.destructive ? FolioTheme.danger : undefined
                focus: true
                onClicked: root.accept()
            }
        }
    }
}
