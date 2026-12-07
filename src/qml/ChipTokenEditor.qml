pragma ComponentBehavior: Bound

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
    property int highlightedSuggestionIndex: -1

    signal addRequested(string token)
    signal removeRequested(string token)
    signal selectRequested(string token)
    signal exitFocusRequested()

    spacing: 6

    property string draftText: ""

    readonly property var suggestions: (typeof libraryStore !== "undefined" && libraryStore)
        ? libraryStore.suggestTokenItems(root.suggestionKind, root.draftText, root.items)
        : []

    onSuggestionsChanged: {
        if (highlightedSuggestionIndex >= suggestions.length) {
            highlightedSuggestionIndex = suggestions.length > 0 ? 0 : -1
        }
    }

    function commitDraft() {
        const raw = draftText
        const parts = raw.split(/[,、]/)
        for (let i = 0; i < parts.length; ++i) {
            const token = parts[i].trim()
            if (token.length > 0) {
                root.addRequested(token)
            }
        }
        draftText = ""
        inputField.text = ""
        highlightedSuggestionIndex = -1
    }

    function applySuggestion(suggestionText: string) {
        root.addRequested(suggestionText)
        const remaining = libraryStore.stripActiveQuery(root.draftText)
        inputField.text = remaining
        root.draftText = remaining
        highlightedSuggestionIndex = -1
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
                id: chipDelegate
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
                        text: chipDelegate.modelData
                        font.pixelSize: 12
                        color: FolioTheme.onSurface
                        anchors.verticalCenter: parent.verticalCenter

                        MouseArea {
                            id: chipHover
                            anchors.fill: parent
                            hoverEnabled: true
                            enabled: root.allowSelectFilter
                            cursorShape: root.allowSelectFilter ? Qt.PointingHandCursor : Qt.ArrowCursor
                            onClicked: root.selectRequested(chipDelegate.modelData)
                        }
                    }

                    FolioIconButton {
                        iconName: "close"
                        iconSize: 13
                        buttonSize: 16
                        iconColor: FolioTheme.onSurfaceVariant
                        toolTipText: "削除"
                        anchors.verticalCenter: parent.verticalCenter
                        onClicked: root.removeRequested(chipDelegate.modelData)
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
                root.highlightedSuggestionIndex = -1
                if (text.indexOf(",") >= 0 || text.indexOf("、") >= 0) {
                    const lastIdx = Math.max(text.lastIndexOf(","), text.lastIndexOf("、"))
                    const before = text.slice(0, lastIdx)
                    const after = text.slice(lastIdx + 1)
                    const parts = before.split(/[,、]/)
                    for (let i = 0; i < parts.length; ++i) {
                        const tok = parts[i].trim()
                        if (tok.length > 0) root.addRequested(tok)
                    }
                    text = after.replace(/^\s+/, "")
                    root.draftText = text
                }
            }
            Keys.onDownPressed: function(event) {
                if (root.suggestions.length > 0) {
                    root.highlightedSuggestionIndex = (root.highlightedSuggestionIndex + 1) % root.suggestions.length
                    event.accepted = true
                }
            }
            Keys.onUpPressed: function(event) {
                if (root.suggestions.length > 0) {
                    root.highlightedSuggestionIndex = root.highlightedSuggestionIndex <= 0
                        ? (root.suggestions.length - 1)
                        : (root.highlightedSuggestionIndex - 1)
                    event.accepted = true
                }
            }
            Keys.onTabPressed: function(event) {
                if (root.suggestions.length > 0 && root.draftText.trim().length > 0) {
                    const idx = root.highlightedSuggestionIndex >= 0 ? root.highlightedSuggestionIndex : 0
                    root.applySuggestion(root.suggestions[idx])
                    event.accepted = true
                }
            }
            Keys.onPressed: function(event) {
                if (event.key === Qt.Key_Backspace && text.length === 0 && root.items && root.items.length > 0) {
                    root.removeRequested(root.items[root.items.length - 1])
                    event.accepted = true
                }
            }
            Keys.onEscapePressed: function(event) {
                root.highlightedSuggestionIndex = -1
                root.exitFocusRequested()
                event.accepted = true
            }
            onAccepted: {
                if (root.highlightedSuggestionIndex >= 0 && root.highlightedSuggestionIndex < root.suggestions.length) {
                    root.applySuggestion(root.suggestions[root.highlightedSuggestionIndex])
                } else if (root.draftText.trim().length > 0) {
                    root.commitDraft()
                } else {
                    root.exitFocusRequested()
                }
            }
        }

        Button {
            text: "追加"
            enabled: root.draftText.trim().length > 0
            Layout.preferredHeight: 34
            onClicked: root.commitDraft()
        }
    }

    Flickable {
        Layout.fillWidth: true
        Layout.preferredHeight: visible ? 28 : 0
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
                    id: sugDelegate
                    required property string modelData
                    required property int index
                    readonly property bool isHighlighted: index === root.highlightedSuggestionIndex
                    height: 24
                    width: sugLbl.implicitWidth + 14
                    radius: 12
                    color: isHighlighted
                        ? FolioTheme.primaryContainer
                        : (sugMa.containsMouse ? FolioTheme.surfaceContainerHigh : FolioTheme.surfaceContainerLow)
                    border.width: 1
                    border.color: isHighlighted ? FolioTheme.focusAccent : FolioTheme.outlineVariant

                    Text {
                        id: sugLbl
                        anchors.centerIn: parent
                        text: "+ " + sugDelegate.modelData
                        font.pixelSize: 11
                        color: sugDelegate.isHighlighted ? FolioTheme.onPrimaryContainer : FolioTheme.onSurfaceVariant
                    }

                    MouseArea {
                        id: sugMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.applySuggestion(sugDelegate.modelData)
                    }
                }
            }
        }
    }
}
