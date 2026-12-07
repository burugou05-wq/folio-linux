pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    title: "アップデート"
    header: null
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 48 : 500, 500)
    padding: 0
    closePolicy: Dialog.CloseOnEscape

    property bool copiedPacmanCommand: false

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
                    text: "Folio のアップデート"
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
                    onClicked: root.accept()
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

        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: 20
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: "現在のバージョン: v" + appUpdater.currentVersion
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    color: FolioTheme.onSurface
                    Layout.fillWidth: true
                }
                Text {
                    text: appUpdater.repoSlug
                    font.pixelSize: 11
                    color: FolioTheme.onSurfaceVariant
                }
            }

            // Status summary card
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: updStatusCol.implicitHeight + 24
                radius: 10
                color: FolioTheme.surfaceContainerLowest
                border.width: 1
                border.color: FolioTheme.outlineVariant

                ColumnLayout {
                    id: updStatusCol
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        BusyIndicator {
                            visible: appUpdater.statusKind === "checking"
                            running: appUpdater.statusKind === "checking"
                            implicitWidth: 18
                            implicitHeight: 18
                        }
                        Text {
                            text: {
                                if (appUpdater.statusMessage.length > 0) return appUpdater.statusMessage
                                if (appUpdater.hasAvailableUpdate) return "新しいバージョン v" + appUpdater.availableVersion + " が利用可能です。"
                                if (appUpdater.statusKind === "upToDate") return "お使いのバージョンは最新です。"
                                return "GitHub Releases で新しいバージョンを確認します。"
                            }
                            font.pixelSize: 12
                            color: appUpdater.statusKind === "error"
                                ? FolioTheme.danger
                                : FolioTheme.onSurface
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }

                    // Release notes if update available
                    ScrollView {
                        visible: appUpdater.hasAvailableUpdate && appUpdater.releaseNotes.length > 0
                        Layout.fillWidth: true
                        Layout.maximumHeight: 160
                        TextArea {
                            readOnly: true
                            text: appUpdater.releaseNotes
                            font.pixelSize: 11
                            color: FolioTheme.onSurfaceVariant
                            wrapMode: TextArea.Wrap
                            background: Rectangle {
                                radius: 6
                                color: FolioTheme.surfaceContainer
                            }
                        }
                    }

                    ProgressBar {
                        visible: appUpdater.downloadProgress > 0.0 && appUpdater.downloadProgress < 1.0
                        Layout.fillWidth: true
                        value: appUpdater.downloadProgress
                    }
                }
            }

            // Arch Linux pacman repository command box
            Rectangle {
                visible: appUpdater.isPackageManaged
                Layout.fillWidth: true
                Layout.preferredHeight: pacCol.implicitHeight + 20
                radius: 10
                color: FolioTheme.surfaceContainer
                border.width: 1
                border.color: FolioTheme.outlineVariant

                ColumnLayout {
                    id: pacCol
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 6

                    Text {
                        text: "パッケージ管理インストール（pacman リポジトリ）"
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        color: FolioTheme.onSurface
                    }
                    Text {
                        text: "システムパッケージとして導入されているため、pacman から更新できます："
                        font.pixelSize: 11
                        color: FolioTheme.onSurfaceVariant
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 36
                        radius: 8
                        color: FolioTheme.surfaceContainerLowest
                        border.width: 1
                        border.color: FolioTheme.outlineVariant

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 8
                            Text {
                                text: appUpdater.pacmanUpdateCommand
                                font.family: "monospace"
                                font.pixelSize: 12
                                color: FolioTheme.onSurface
                                Layout.fillWidth: true
                            }
                            Button {
                                text: root.copiedPacmanCommand ? "コピー済み" : "コピー"
                                font.pixelSize: 11
                                onClicked: {
                                    libraryStore.copyToClipboard(appUpdater.pacmanUpdateCommand)
                                    libraryStore.notifyToast("更新コマンドをコピーしました", false)
                                    root.copiedPacmanCommand = true
                                }
                            }
                        }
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
                spacing: 8

                Button {
                    visible: appUpdater.releaseUrl.length > 0
                    text: "GitHub で見る"
                    onClicked: libraryStore.openExternalUrl(appUpdater.releaseUrl)
                }

                Item { Layout.fillWidth: true }

                Button {
                    text: "更新を確認"
                    enabled: appUpdater.statusKind !== "checking"
                    onClicked: appUpdater.checkForUpdates(true)
                }

                Button {
                    visible: !appUpdater.isPackageManaged && appUpdater.hasAvailableUpdate
                    highlighted: true
                    text: "リリースページを開く"
                    onClicked: appUpdater.installPortableUpdate()
                }

                Button {
                    text: "閉じる"
                    onClicked: root.accept()
                }
            }
        }
    }
}
