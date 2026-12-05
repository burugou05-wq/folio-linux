import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    title: "リンクから作品を追加"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 48 : 540, 540)
    padding: 0
    closePolicy: libraryStore.isLinkDownloading ? Dialog.NoAutoClose : Dialog.CloseOnEscape

    signal openPixivLoginRequested()

    onOpened: {
        libraryStore.clearLinkDownloadError()
        var clip = libraryStore.clipboardText()
        if (urlField.text.trim().length === 0 && libraryStore.clipboardHasSupportedUrl()) {
            urlField.text = clip.trim()
        }
        urlField.forceActiveFocus()
    }

    Connections {
        target: libraryStore
        function onLinkQuickAddFinished() {
            if (root.visible) {
                urlField.text = ""
                root.accept()
            }
        }
        function onQueuedImportReady() {
            if (root.visible) {
                urlField.text = ""
                root.accept()
            }
        }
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
            height: 52
            color: "transparent"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 14

                Text {
                    text: "X / pixiv リンクから追加"
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    color: FolioTheme.onSurface
                    Layout.fillWidth: true
                }

                Rectangle {
                    width: 30
                    height: 30
                    radius: 15
                    enabled: !libraryStore.isLinkDownloading
                    opacity: enabled ? 1.0 : 0.4
                    color: closeMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                    MaterialIcon {
                        anchors.centerIn: parent
                        iconName: "close"
                        iconSize: 18
                        color: FolioTheme.onSurfaceVariant
                    }
                    MouseArea {
                        id: closeMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.reject()
                    }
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

            Text {
                text: "対応URL: X / Twitter ポスト、x.com / pbs.twimg.com 画像URL、pixiv 作品URL・画像URL"
                font.pixelSize: 12
                color: FolioTheme.onSurfaceVariant
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                TextField {
                    id: urlField
                    Layout.fillWidth: true
                    enabled: !libraryStore.isLinkDownloading
                    placeholderText: "https://x.com/.../status/... または https://www.pixiv.net/artworks/..."
                    font.pixelSize: 13
                    selectByMouse: true
                    background: Rectangle {
                        radius: 8
                        color: FolioTheme.surfaceContainerLowest
                        border.width: urlField.activeFocus ? 1.5 : 1
                        border.color: urlField.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                    }
                    Keys.onReturnPressed: {
                        if (urlField.text.trim().length > 0 && !libraryStore.isLinkDownloading) {
                            libraryStore.startXLinkDownload(urlField.text, false)
                        }
                    }
                }

                Button {
                    text: "貼り付け"
                    enabled: !libraryStore.isLinkDownloading
                    onClicked: {
                        var t = libraryStore.clipboardText()
                        if (t.length > 0) urlField.text = t.trim()
                    }
                }
            }

            // Pixiv Account Status Bar
            Rectangle {
                Layout.fillWidth: true
                height: 44
                radius: 8
                color: FolioTheme.surfaceContainer
                border.width: 1
                border.color: FolioTheme.outlineVariant

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 10
                    spacing: 8

                    MaterialIcon {
                        iconName: libraryStore.pixivAuthService.signedIn ? "verified_user" : "person_outline"
                        iconSize: 17
                        color: libraryStore.pixivAuthService.signedIn ? FolioTheme.success : FolioTheme.onSurfaceVariant
                    }

                    Text {
                        text: libraryStore.pixivAuthService.signedIn
                            ? ("pixiv ログイン済み (" + libraryStore.pixivAuthService.accountLabel + ")")
                            : "R-18 / 非公開作品の取得には pixiv ログインが必要です"
                        font.pixelSize: 12
                        color: FolioTheme.onSurfaceVariant
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    Button {
                        text: libraryStore.pixivAuthService.signedIn ? "アカウント管理" : "pixiv ログイン"
                        font.pixelSize: 11
                        enabled: !libraryStore.isLinkDownloading
                        onClicked: root.openPixivLoginRequested()
                    }
                }
            }

            // Progress Bar when fetching
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                visible: libraryStore.isLinkDownloading

                ProgressBar {
                    Layout.fillWidth: true
                    indeterminate: true
                }

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: "画像とメタデータを取得中..."
                        font.pixelSize: 12
                        color: FolioTheme.onSurfaceVariant
                        Layout.fillWidth: true
                    }
                    Button {
                        text: "中止"
                        font.pixelSize: 11
                        onClicked: libraryStore.cancelXLinkDownload()
                    }
                }
            }

            // Error display
            Rectangle {
                visible: libraryStore.linkDownloadError.length > 0
                Layout.fillWidth: true
                implicitHeight: errCol.implicitHeight + 20
                radius: 8
                color: Qt.rgba(FolioTheme.danger.r, FolioTheme.danger.g, FolioTheme.danger.b, 0.10)
                border.width: 1
                border.color: Qt.rgba(FolioTheme.danger.r, FolioTheme.danger.g, FolioTheme.danger.b, 0.45)

                ColumnLayout {
                    id: errCol
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 8

                    Text {
                        text: libraryStore.linkDownloadError
                        font.pixelSize: 12
                        color: FolioTheme.danger
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    Button {
                        visible: libraryStore.showPixivLoginHint
                        text: "pixiv にログインして再試行"
                        font.pixelSize: 12
                        onClicked: root.openPixivLoginRequested()
                    }
                }
            }
        }

        // Footer
        Rectangle {
            Layout.fillWidth: true
            height: 58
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
                    text: "閉じる"
                    enabled: !libraryStore.isLinkDownloading
                    onClicked: root.reject()
                }

                Button {
                    text: "すぐ保存"
                    enabled: !libraryStore.isLinkDownloading && urlField.text.trim().length > 0
                    onClicked: libraryStore.startXLinkDownload(urlField.text, true)
                }

                Button {
                    highlighted: true
                    text: "確認して追加"
                    enabled: !libraryStore.isLinkDownloading && urlField.text.trim().length > 0
                    onClicked: libraryStore.startXLinkDownload(urlField.text, false)
                }
            }
        }
    }
}
