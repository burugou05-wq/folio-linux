pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    title: "選択中の作品を一括編集"
    header: null
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 48 : 540, 540)
    height: Math.min(parent ? parent.height - 48 : 560, 560)
    padding: 0
    closePolicy: Dialog.CloseOnEscape

    property var targetArtworkIds: []

    property bool applyArtist: false
    property string draftArtist: ""
    property bool applyWorkKind: false
    property string draftWorkKind: "original"
    property bool applyMediaKind: false
    property string draftMediaKind: "illustration"
    property bool applySeries: false
    property string draftSeries: ""
    property var addTags: []
    property var addCharacters: []

    function openForIds(ids: var) {
        targetArtworkIds = ids ? ids.slice() : []
        applyArtist = false
        draftArtist = ""
        applyWorkKind = false
        draftWorkKind = "original"
        applyMediaKind = false
        draftMediaKind = "illustration"
        applySeries = false
        draftSeries = ""
        addTags = []
        addCharacters = []
        open()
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
            Layout.preferredHeight: 52
            color: "transparent"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 14

                Text {
                    text: "一括編集 (" + root.targetArtworkIds.length + " 作品)"
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    color: FolioTheme.onSurface
                    Layout.fillWidth: true
                }

                FolioIconButton {
                    iconName: "close"
                    iconSize: 18
                    buttonSize: 30
                    iconColor: FolioTheme.onSurfaceVariant
                    toolTipText: "閉じる"
                    onClicked: root.reject()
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

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: batchBody.implicitHeight + 32
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: batchBody
                width: parent.width - 40
                x: 20
                y: 16
                spacing: 12

                // Artist
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    CheckBox {
                        text: "作者を変更する"
                        checked: root.applyArtist
                        onToggled: root.applyArtist = checked
                    }
                    TextField {
                        id: batchArtistField
                        Layout.fillWidth: true
                        enabled: root.applyArtist
                        text: root.draftArtist
                        onTextChanged: root.draftArtist = text
                        placeholderText: "作者名"
                        font.pixelSize: 13
                        selectByMouse: true
                        background: Rectangle {
                            radius: 8
                            color: FolioTheme.surfaceContainerLowest
                            border.width: batchArtistField.activeFocus ? 1.5 : 1
                            border.color: batchArtistField.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                        }
                    }
                }

                // WorkKind
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    CheckBox {
                        text: "区分を変更する"
                        checked: root.applyWorkKind
                        onToggled: root.applyWorkKind = checked
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        enabled: root.applyWorkKind
                        spacing: 8
                        FolioPillButton {
                            Layout.fillWidth: true
                            text: "オリジナル"
                            active: root.draftWorkKind === "original"
                            onClicked: root.draftWorkKind = "original"
                        }
                        FolioPillButton {
                            Layout.fillWidth: true
                            text: "二次創作"
                            active: root.draftWorkKind === "derivative"
                            onClicked: root.draftWorkKind = "derivative"
                        }
                    }
                }

                // MediaKind
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    CheckBox {
                        text: "種別を変更する"
                        checked: root.applyMediaKind
                        onToggled: root.applyMediaKind = checked
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        enabled: root.applyMediaKind
                        spacing: 8
                        FolioPillButton {
                            Layout.fillWidth: true
                            text: "イラスト"
                            active: root.draftMediaKind === "illustration"
                            onClicked: root.draftMediaKind = "illustration"
                        }
                        FolioPillButton {
                            Layout.fillWidth: true
                            text: "漫画"
                            active: root.draftMediaKind === "manga"
                            onClicked: root.draftMediaKind = "manga"
                        }
                    }
                }

                // Source Series
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    CheckBox {
                        text: "原作・シリーズを変更する（二次創作のみ）"
                        checked: root.applySeries
                        onToggled: root.applySeries = checked
                    }
                    TextField {
                        id: batchSeriesField
                        Layout.fillWidth: true
                        enabled: root.applySeries
                        text: root.draftSeries
                        onTextChanged: root.draftSeries = text
                        placeholderText: "原作名 / シリーズ名"
                        font.pixelSize: 13
                        selectByMouse: true
                        background: Rectangle {
                            radius: 8
                            color: FolioTheme.surfaceContainerLowest
                            border.width: batchSeriesField.activeFocus ? 1.5 : 1
                            border.color: batchSeriesField.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                        }
                    }
                }

                // Add Characters
                ChipTokenEditor {
                    id: batchCharEditor
                    Layout.fillWidth: true
                    title: "キャラクターを追加"
                    placeholder: "追加するキャラクター..."
                    suggestionKind: "character"
                    items: root.addCharacters
                    onAddRequested: function(token) {
                        const list = root.addCharacters.slice()
                        if (list.indexOf(token) < 0) {
                            list.push(token)
                            root.addCharacters = list
                        }
                    }
                    onRemoveRequested: function(token) {
                        root.addCharacters = root.addCharacters.filter(function(t) { return t !== token })
                    }
                }

                // Add Tags
                ChipTokenEditor {
                    id: batchTagEditor
                    Layout.fillWidth: true
                    title: "タグを追加"
                    placeholder: "追加するタグ..."
                    suggestionKind: "tag"
                    items: root.addTags
                    onAddRequested: function(token) {
                        const list = root.addTags.slice()
                        if (list.indexOf(token) < 0) {
                            list.push(token)
                            root.addTags = list
                        }
                    }
                    onRemoveRequested: function(token) {
                        root.addTags = root.addTags.filter(function(t) { return t !== token })
                    }
                }
            }
        }

        // Footer
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 54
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
                    onClicked: root.reject()
                }

                Button {
                    highlighted: true
                    text: "適用"
                    enabled: root.targetArtworkIds.length > 0
                    onClicked: {
                        batchCharEditor.commitDraft()
                        batchTagEditor.commitDraft()
                        libraryStore.batchEditMetadata(
                            root.targetArtworkIds,
                            root.draftArtist, root.applyArtist,
                            root.draftWorkKind, root.applyWorkKind,
                            root.draftMediaKind, root.applyMediaKind,
                            root.draftSeries, root.applySeries,
                            root.addTags,
                            root.addCharacters)
                        root.accept()
                    }
                }
            }
        }
    }
}
