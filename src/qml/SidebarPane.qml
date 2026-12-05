import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: FolioTheme.surfaceContainerLow

    signal openSyncDialog()
    signal openHelpDialog()

    component SidebarSectionHeader: Rectangle {
        property string title: ""
        property bool expanded: true
        signal toggled()

        width: ListView.view ? ListView.view.width : parent.width
        height: 30
        color: "transparent"

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 10
            spacing: 6

            Text {
                text: title
                font.pixelSize: 11
                font.weight: Font.Medium
                color: FolioTheme.onSurfaceVariant
                Layout.fillWidth: true
                elide: Text.ElideRight
            }

            MaterialIcon {
                iconName: expanded ? "keyboard_arrow_down" : "chevron_right"
                iconSize: 16
                color: FolioTheme.onSurfaceVariant
            }
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: parent.toggled()
        }
    }

    component SidebarRow: Rectangle {
        property string label: ""
        property string iconName: ""
        property int count: 0
        property bool selected: false
        signal activated()

        width: parent ? parent.width : 220
        height: 36
        radius: 18
        color: selected
            ? FolioTheme.primaryContainer
            : (rowMa.containsMouse ? FolioTheme.hoverOverlay : "transparent")

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            spacing: 10

            MaterialIcon {
                iconName: parent.parent.iconName
                iconSize: 18
                filled: parent.parent.selected
                color: parent.parent.selected ? FolioTheme.onPrimaryContainer : FolioTheme.onSurfaceVariant
            }

            Text {
                text: parent.parent.label
                font.pixelSize: 13
                font.weight: parent.parent.selected ? Font.DemiBold : Font.Normal
                color: parent.parent.selected ? FolioTheme.onPrimaryContainer : FolioTheme.onSurface
                elide: Text.ElideRight
                Layout.fillWidth: true
            }

            Text {
                visible: parent.parent.count > 0
                text: parent.parent.count
                font.pixelSize: 11
                font.features: ({ "tnum": 1 })
                color: parent.parent.selected ? FolioTheme.onPrimaryContainer : FolioTheme.onSurfaceVariant
            }
        }

        MouseArea {
            id: rowMa
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: parent.activated()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: sidebarContent.implicitHeight + 16
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            Column {
                id: sidebarContent
                width: parent.width - 16
                x: 8
                y: 8
                spacing: 2

                // ライブラリ
                SidebarSectionHeader {
                    width: parent.width
                    title: "ライブラリ"
                    expanded: libraryStore.sidebarLibraryExpanded
                    onToggled: libraryStore.sidebarLibraryExpanded = !libraryStore.sidebarLibraryExpanded
                }
                Column {
                    width: parent.width
                    spacing: 2
                    visible: libraryStore.sidebarLibraryExpanded

                    SidebarRow {
                        width: parent.width
                        label: "すべての作品"
                        iconName: "grid_view"
                        count: libraryStore.totalArtworkCount
                        selected: libraryStore.selectedFilterType === "all" && !libraryStore.hasSelectedArtwork
                        onActivated: libraryStore.navigateToFilter("all")
                    }
                    SidebarRow {
                        width: parent.width
                        label: "お気に入り"
                        iconName: "star"
                        count: libraryStore.favoritesCount
                        selected: libraryStore.selectedFilterType === "favorites" && !libraryStore.hasSelectedArtwork
                        onActivated: libraryStore.navigateToFilter("favorites")
                    }
                    SidebarRow {
                        width: parent.width
                        label: "複数ページ作品"
                        iconName: "layers"
                        count: libraryStore.multiPageCount
                        selected: libraryStore.selectedFilterType === "multiPage" && !libraryStore.hasSelectedArtwork
                        onActivated: libraryStore.navigateToFilter("multiPage")
                    }
                }

                Item { width: 1; height: 6 }

                // 区分
                SidebarSectionHeader {
                    width: parent.width
                    title: "区分"
                    expanded: libraryStore.sidebarKindExpanded
                    onToggled: libraryStore.sidebarKindExpanded = !libraryStore.sidebarKindExpanded
                }
                Column {
                    width: parent.width
                    spacing: 2
                    visible: libraryStore.sidebarKindExpanded

                    SidebarRow {
                        width: parent.width
                        label: "オリジナル"
                        iconName: "edit"
                        count: libraryStore.originalCount
                        selected: libraryStore.selectedFilterType === "original" && !libraryStore.hasSelectedArtwork
                        onActivated: libraryStore.navigateToFilter("original")
                    }
                    SidebarRow {
                        width: parent.width
                        label: "二次創作"
                        iconName: "menu_book"
                        count: libraryStore.derivativeCount
                        selected: libraryStore.selectedFilterType === "derivative" && !libraryStore.hasSelectedArtwork
                        onActivated: libraryStore.navigateToFilter("derivative")
                    }
                }

                // 元作品
                Item { width: 1; height: 6; visible: libraryStore.allSeries.length > 0 }
                SidebarSectionHeader {
                    width: parent.width
                    visible: libraryStore.allSeries.length > 0
                    title: "元作品"
                    expanded: libraryStore.sidebarSeriesExpanded
                    onToggled: libraryStore.sidebarSeriesExpanded = !libraryStore.sidebarSeriesExpanded
                }
                Column {
                    width: parent.width
                    spacing: 2
                    visible: libraryStore.allSeries.length > 0 && libraryStore.sidebarSeriesExpanded
                    Repeater {
                        model: libraryStore.allSeries
                        delegate: SidebarRow {
                            required property var modelData
                            width: parent.width
                            label: modelData.name
                            iconName: "auto_stories"
                            count: modelData.count
                            selected: libraryStore.selectedFilterType === "series"
                                      && libraryStore.selectedFilterValue === modelData.name
                                      && !libraryStore.hasSelectedArtwork
                            onActivated: libraryStore.navigateToFilter("series", modelData.name)
                        }
                    }
                }

                // キャラクター
                Item { width: 1; height: 6; visible: libraryStore.allCharacters.length > 0 }
                SidebarSectionHeader {
                    width: parent.width
                    visible: libraryStore.allCharacters.length > 0
                    title: "キャラクター"
                    expanded: libraryStore.sidebarCharactersExpanded
                    onToggled: libraryStore.sidebarCharactersExpanded = !libraryStore.sidebarCharactersExpanded
                }
                Column {
                    width: parent.width
                    spacing: 2
                    visible: libraryStore.allCharacters.length > 0 && libraryStore.sidebarCharactersExpanded
                    Repeater {
                        model: libraryStore.allCharacters
                        delegate: SidebarRow {
                            required property var modelData
                            width: parent.width
                            label: modelData.name
                            iconName: "face"
                            count: modelData.count
                            selected: libraryStore.selectedFilterType === "character"
                                      && libraryStore.selectedFilterValue === modelData.name
                                      && !libraryStore.hasSelectedArtwork
                            onActivated: libraryStore.navigateToFilter("character", modelData.name)
                        }
                    }
                }

                // 作者
                Item { width: 1; height: 6; visible: libraryStore.allArtists.length > 0 }
                SidebarSectionHeader {
                    width: parent.width
                    visible: libraryStore.allArtists.length > 0
                    title: "作者"
                    expanded: libraryStore.sidebarArtistsExpanded
                    onToggled: libraryStore.sidebarArtistsExpanded = !libraryStore.sidebarArtistsExpanded
                }
                Column {
                    width: parent.width
                    spacing: 2
                    visible: libraryStore.allArtists.length > 0 && libraryStore.sidebarArtistsExpanded
                    Repeater {
                        model: libraryStore.allArtists
                        delegate: SidebarRow {
                            required property var modelData
                            width: parent.width
                            label: modelData.name
                            iconName: "person"
                            count: modelData.count
                            selected: libraryStore.selectedFilterType === "artist"
                                      && libraryStore.selectedFilterValue === modelData.name
                                      && !libraryStore.hasSelectedArtwork
                            onActivated: libraryStore.navigateToFilter("artist", modelData.name)
                        }
                    }
                }

                // タグ
                Item { width: 1; height: 6; visible: libraryStore.allTags.length > 0 }
                SidebarSectionHeader {
                    width: parent.width
                    visible: libraryStore.allTags.length > 0
                    title: "タグ"
                    expanded: libraryStore.sidebarTagsExpanded
                    onToggled: libraryStore.sidebarTagsExpanded = !libraryStore.sidebarTagsExpanded
                }
                Column {
                    width: parent.width
                    spacing: 2
                    visible: libraryStore.allTags.length > 0 && libraryStore.sidebarTagsExpanded
                    Repeater {
                        model: libraryStore.allTags
                        delegate: SidebarRow {
                            required property var modelData
                            width: parent.width
                            label: modelData.name
                            iconName: "label"
                            count: modelData.count
                            selected: libraryStore.selectedFilterType === "tag"
                                      && libraryStore.selectedFilterValue === modelData.name
                                      && !libraryStore.hasSelectedArtwork
                            onActivated: libraryStore.navigateToFilter("tag", modelData.name)
                        }
                    }
                }
            }
        }

        // Bottom hairline divider + Google Drive Sync + Help bar
        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: FolioTheme.outlineVariant
        }

        Rectangle {
            Layout.fillWidth: true
            height: 54
            color: FolioTheme.surfaceContainerLow

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 8
                spacing: 4

                Rectangle {
                    Layout.fillWidth: true
                    height: 40
                    radius: FolioTheme.radiusSmall
                    color: syncBtnMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 6
                        anchors.rightMargin: 6
                        spacing: 8

                        MaterialIcon {
                            iconName: libraryStore.authService.signedIn ? "cloud_done" : "cloud_off"
                            iconSize: 18
                            color: libraryStore.authService.signedIn ? FolioTheme.success : FolioTheme.onSurfaceVariant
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
                                text: libraryStore.authService.signedIn
                                    ? (libraryStore.authService.signedInEmail.length > 0 ? libraryStore.authService.signedInEmail : "連携中")
                                    : "未連携・クリックで設定"
                                font.pixelSize: 11
                                color: FolioTheme.onSurfaceVariant
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }
                    }

                    MouseArea {
                        id: syncBtnMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.openSyncDialog()
                    }
                }

                Rectangle {
                    width: 34
                    height: 34
                    radius: 17
                    color: helpBtnMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"

                    MaterialIcon {
                        anchors.centerIn: parent
                        iconName: "help"
                        iconSize: 18
                        color: FolioTheme.onSurfaceVariant
                    }

                    ToolTip.visible: helpBtnMa.containsMouse
                    ToolTip.text: "Folio ヘルプ・ショートカット (F1 / Ctrl+?)"
                    ToolTip.delay: 500

                    MouseArea {
                        id: helpBtnMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.openHelpDialog()
                    }
                }
            }
        }
    }
}
