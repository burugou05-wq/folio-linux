pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

AbstractButton {
    id: root

    property string iconName: ""
    property int iconSize: 16
    property bool filled: false
    property bool highlighted: false
    property bool active: false
    property color containerColor: FolioTheme.surfaceContainer
    property color hoverContainerColor: FolioTheme.surfaceContainerHigh
    property color borderColor: FolioTheme.outlineVariant
    property real cornerRadius: 8
    property int buttonHeight: 34
    property int sidePadding: 10
    property string toolTipText: ""
    property color iconTint: "transparent"
    property bool spinIcon: false

    implicitWidth: rowItem.implicitWidth + sidePadding * 2
    implicitHeight: buttonHeight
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
            if (root.highlighted) {
                return root.hovered
                    ? Qt.darker(FolioTheme.primary, FolioTheme.darkMode ? 0.92 : 1.08)
                    : FolioTheme.primary
            }
            if (root.active) {
                return FolioTheme.surfaceContainerLowest
            }
            if (root.down) return FolioTheme.pressedOverlay
            if (root.hovered) return root.hoverContainerColor
            return root.containerColor
        }
        border.width: root.visualFocus ? 2 : (root.highlighted ? 0 : 1)
        border.color: root.visualFocus ? FolioTheme.focusAccent : root.borderColor
    }

    contentItem: Item {
        Row {
            id: rowItem
            anchors.centerIn: parent
            spacing: 5
            opacity: root.enabled ? 1.0 : 0.45

            MaterialIcon {
                visible: root.iconName.length > 0
                iconName: root.iconName
                iconSize: root.iconSize
                filled: root.filled
                color: root.iconTint.a > 0 ? root.iconTint
                    : (root.highlighted ? FolioTheme.onPrimary : FolioTheme.onSurface)
                anchors.verticalCenter: parent.verticalCenter
                RotationAnimator on rotation {
                    from: 360
                    to: 0
                    duration: 1200
                    loops: Animation.Infinite
                    running: root.spinIcon
                }
                onRotationChanged: if (!root.spinIcon && rotation !== 0) rotation = 0
            }

            Text {
                visible: root.text.length > 0
                text: root.text
                font.pixelSize: 12
                font.weight: (root.highlighted || root.active) ? Font.Medium : Font.Normal
                color: root.highlighted ? FolioTheme.onPrimary : FolioTheme.onSurface
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
}
