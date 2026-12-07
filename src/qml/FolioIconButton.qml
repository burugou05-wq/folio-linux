pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

AbstractButton {
    id: root

    property string iconName: ""
    property int iconSize: 18
    property bool filled: false
    property color iconColor: FolioTheme.onSurface
    property color containerColor: "transparent"
    property color activeContainerColor: FolioTheme.primaryContainer
    property color borderColor: "transparent"
    property int borderWidth: 0
    property int buttonSize: 32
    property real cornerRadius: buttonSize / 2
    property string toolTipText: ""

    implicitWidth: buttonSize
    implicitHeight: buttonSize
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Accessible.role: Accessible.Button
    Accessible.name: text.length > 0 ? text : (toolTipText.length > 0 ? toolTipText : iconName)

    ToolTip.visible: hovered && toolTipText.length > 0
    ToolTip.text: toolTipText
    ToolTip.delay: 450

    background: Rectangle {
        radius: root.cornerRadius
        color: {
            if (!root.enabled) return root.containerColor
            if (root.down) return FolioTheme.pressedOverlay
            if (root.checked) return root.activeContainerColor
            if (root.hovered) return FolioTheme.hoverOverlay
            return root.containerColor
        }
        border.width: root.visualFocus ? 2 : root.borderWidth
        border.color: root.visualFocus ? FolioTheme.focusAccent : root.borderColor
    }

    contentItem: Item {
        MaterialIcon {
            anchors.centerIn: parent
            iconName: root.iconName
            iconSize: root.iconSize
            filled: root.filled
            color: root.iconColor
            opacity: root.enabled ? 1.0 : 0.38
        }
    }
}
