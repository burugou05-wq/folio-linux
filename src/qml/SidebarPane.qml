pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: FolioTheme.surfaceContainerLow

    signal openSyncDialog()
    signal openHelpDialog()

    property string filterText: ""

    function matchesFilter(name: string): bool {
        const q = root.filterText.trim().toLowerCase()
        return q.length === 0 || name.toLowerCase().indexOf(q) >= 0
    }

    function buildDynamicSection(rows: var, key: string, title: string, icon: string, filterType: string, list: var, expanded: bool) {
        const filtered = []
        for (let i = 0; i < list.length; ++i) {
            if (matchesFilter(list[i].name)) filtered.push(list[i])
        }
        if (filtered.length === 0) return
        rows.push({ kind: "spacer" })
        rows.push({ kind: "header", key: key, title: title + (root.filterText.trim().length > 0 ? " (" + filtered.length + ")" : ""), expanded: expanded })
        if (!expanded && root.filterText.trim().length === 0) return
        for (let j = 0; j < filtered.length; ++j) {
            rows.push({ kind: "row", label: filtered[j].name, icon: icon, count: filtered[j].count, filterType: filterType, value: filtered[j].name })
        }
    }

    readonly property var sidebarRows: {
        const rows = []
        rows.push({ kind: "header", key: "library", title: "ライブラリ", expanded: libraryStore.sidebarLibraryExpanded })
        if (libraryStore.sidebarLibraryExpanded) {
            rows.push({ kind: "row", label: "すべての作品", icon: "grid_view", count: libraryStore.totalArtworkCount, filterType: "all", value: "" })
            rows.push({ kind: "row", label: "お気に入り", icon: "star", count: libraryStore.favoritesCount, filterType: "favorites", value: "" })
            rows.push({ kind: "row", label: "複数ページ作品", icon: "layers", count: libraryStore.multiPageCount, filterType: "multiPage", value: "" })
            rows.push({ kind: "row", label: "ゴミ箱", icon: "delete", count: libraryStore.trashCount, filterType: "trash", value: "" })
        }
        rows.push({ kind: "spacer" })
        rows.push({ kind: "header", key: "kind", title: "区分", expanded: libraryStore.sidebarKindExpanded })
        if (libraryStore.sidebarKindExpanded) {
            rows.push({ kind: "row", label: "オリジナル", icon: "edit", count: libraryStore.originalCount, filterType: "original", value: "" })
            rows.push({ kind: "row", label: "二次創作", icon: "menu_book", count: libraryStore.derivativeCount, filterType: "derivative", value: "" })
        }
        buildDynamicSection(rows, "series", "元作品", "auto_stories", "series", libraryStore.allSeries, libraryStore.sidebarSeriesExpanded)
        buildDynamicSection(rows, "characters", "キャラクター", "face", "character", libraryStore.allCharacters, libraryStore.sidebarCharactersExpanded)
        buildDynamicSection(rows, "artists", "作者", "person", "artist", libraryStore.allArtists, libraryStore.sidebarArtistsExpanded)
        buildDynamicSection(rows, "tags", "タグ", "label", "tag", libraryStore.allTags, libraryStore.sidebarTagsExpanded)
        return rows
    }

    function toggleSection(key: string) {
        switch (key) {
        case "library": libraryStore.sidebarLibraryExpanded = !libraryStore.sidebarLibraryExpanded; break
        case "kind": libraryStore.sidebarKindExpanded = !libraryStore.sidebarKindExpanded; break
        case "series": libraryStore.sidebarSeriesExpanded = !libraryStore.sidebarSeriesExpanded; break
        case "characters": libraryStore.sidebarCharactersExpanded = !libraryStore.sidebarCharactersExpanded; break
        case "artists": libraryStore.sidebarArtistsExpanded = !libraryStore.sidebarArtistsExpanded; break
        case "tags": libraryStore.sidebarTagsExpanded = !libraryStore.sidebarTagsExpanded; break
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Sidebar filter field
        Rectangle {
            Layout.fillWidth: true
            Layout.margins: 8
            Layout.bottomMargin: 2
            Layout.preferredHeight: 32
            radius: 16
            color: FolioTheme.surfaceContainerLowest
            border.width: sidebarFilterField.activeFocus ? 1.5 : 1
            border.color: sidebarFilterField.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 6
                spacing: 6

                MaterialIcon {
                    iconName: "search"
                    iconSize: 14
                    color: FolioTheme.onSurfaceVariant
                }

                TextInput {
                    id: sidebarFilterField
                    Layout.fillWidth: true
                    font.pixelSize: 12
                    color: FolioTheme.onSurface
                    selectByMouse: true
                    clip: true
                    onTextChanged: root.filterText = text
                    Keys.onEscapePressed: text = ""
                    Accessible.name: "タグ・作者などを絞り込み"

                    Text {
                        visible: sidebarFilterField.text.length === 0
                        text: "タグ・作者などを絞り込み"
                        font.pixelSize: 12
                        color: FolioTheme.onSurfaceVariant
                        anchors.verticalCenter: parent.verticalCenter
                        elide: Text.ElideRight
                        width: parent.width
                    }
                }

                FolioIconButton {
                    visible: sidebarFilterField.text.length > 0
                    iconName: "close"
                    iconSize: 13
                    buttonSize: 20
                    iconColor: FolioTheme.onSurfaceVariant
                    toolTipText: "絞り込みをクリア"
                    onClicked: sidebarFilterField.text = ""
                }
            }
        }

        ListView {
            id: sidebarList
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            spacing: 2
            model: root.sidebarRows
            reuseItems: true
            cacheBuffer: 400

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Loader {
                id: rowLoader
                required property var modelData
                width: sidebarList.width
                sourceComponent: rowLoader.modelData.kind === "header" ? headerComp
                    : (rowLoader.modelData.kind === "spacer" ? spacerComp : rowComp)

                Component {
                    id: spacerComp
                    Item { height: 6 }
                }

                Component {
                    id: headerComp
                    Rectangle {
                        height: 30
                        color: "transparent"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 10
                            spacing: 6

                            Text {
                                text: rowLoader.modelData.title
                                font.pixelSize: 11
                                font.weight: Font.Medium
                                color: FolioTheme.onSurfaceVariant
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }

                            MaterialIcon {
                                iconName: rowLoader.modelData.expanded ? "keyboard_arrow_down" : "chevron_right"
                                iconSize: 16
                                color: FolioTheme.onSurfaceVariant
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.toggleSection(rowLoader.modelData.key)
                        }
                    }
                }

                Component {
                    id: rowComp
                    Rectangle {
                        id: sideRow
                        readonly property bool selected: libraryStore.selectedFilterType === rowLoader.modelData.filterType
                            && (rowLoader.modelData.value.length === 0 || libraryStore.selectedFilterValue === rowLoader.modelData.value)
                            && !libraryStore.hasSelectedArtwork
                        height: 36
                        radius: 18
                        color: selected
                            ? FolioTheme.primaryContainer
                            : (rowMa.containsMouse ? FolioTheme.hoverOverlay : "transparent")
                        Accessible.role: Accessible.Button
                        Accessible.name: rowLoader.modelData.label

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 10

                            MaterialIcon {
                                iconName: rowLoader.modelData.icon
                                iconSize: 18
                                filled: sideRow.selected
                                color: sideRow.selected ? FolioTheme.onPrimaryContainer : FolioTheme.onSurfaceVariant
                            }

                            Text {
                                text: rowLoader.modelData.label
                                font.pixelSize: 13
                                font.weight: sideRow.selected ? Font.DemiBold : Font.Normal
                                color: sideRow.selected ? FolioTheme.onPrimaryContainer : FolioTheme.onSurface
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }

                            Text {
                                visible: rowLoader.modelData.count > 0
                                text: rowLoader.modelData.count
                                font.pixelSize: 11
                                font.features: ({ "tnum": 1 })
                                color: sideRow.selected ? FolioTheme.onPrimaryContainer : FolioTheme.onSurfaceVariant
                            }
                        }

                        MouseArea {
                            id: rowMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: libraryStore.navigateToFilter(rowLoader.modelData.filterType, rowLoader.modelData.value)
                        }
                    }
                }
            }
        }

        // Bottom hairline divider + Google Drive Sync + Help bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: FolioTheme.outlineVariant
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 54
            color: FolioTheme.surfaceContainerLow

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 8
                spacing: 4

                AbstractButton {
                    id: syncBtn
                    Layout.fillWidth: true
                    Layout.preferredHeight: 40
                    hoverEnabled: true
                    focusPolicy: Qt.TabFocus
                    Accessible.name: "Google Drive 同期設定"
                    onClicked: root.openSyncDialog()

                    ToolTip.visible: hovered
                    ToolTip.delay: 500
                    ToolTip.text: libraryStore.lastSyncedAtText.length > 0
                        ? "最終同期: " + libraryStore.lastSyncedAtText
                        : "Google Drive 同期の設定"

                    background: Rectangle {
                        radius: FolioTheme.radiusSmall
                        color: syncBtn.hovered ? FolioTheme.hoverOverlay : "transparent"
                        border.width: syncBtn.visualFocus ? 2 : 0
                        border.color: FolioTheme.focusAccent
                    }

                    contentItem: RowLayout {
                        spacing: 8

                        MaterialIcon {
                            Layout.leftMargin: 6
                            iconName: libraryStore.isSyncing ? "sync"
                                : (libraryStore.authService.signedIn ? "cloud_done" : "cloud_off")
                            iconSize: 18
                            color: libraryStore.syncStatusKind === "error" ? FolioTheme.danger
                                : (libraryStore.authService.signedIn ? FolioTheme.success : FolioTheme.onSurfaceVariant)
                            RotationAnimator on rotation {
                                from: 360
                                to: 0
                                duration: 1200
                                loops: Animation.Infinite
                                running: libraryStore.isSyncing
                            }
                            onRotationChanged: if (!libraryStore.isSyncing && rotation !== 0) rotation = 0
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Text {
                                text: "Google Drive 同期"
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                color: FolioTheme.onSurface
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            Text {
                                text: libraryStore.isSyncing ? "同期中..."
                                    : (libraryStore.authService.signedIn
                                        ? (libraryStore.authService.signedInEmail.length > 0 ? libraryStore.authService.signedInEmail : "連携中")
                                        : "未連携・クリックで設定")
                                font.pixelSize: 11
                                color: FolioTheme.onSurfaceVariant
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }
                    }
                }

                FolioIconButton {
                    iconName: "help"
                    iconSize: 18
                    buttonSize: 34
                    iconColor: FolioTheme.onSurfaceVariant
                    toolTipText: "Folio ヘルプ・ショートカット (F1 / Ctrl+?)"
                    onClicked: root.openHelpDialog()
                }
            }
        }
    }
}
