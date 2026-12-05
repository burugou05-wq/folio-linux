import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtWebEngine

Dialog {
    id: root
    title: "pixiv アカウント連携"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 48 : 760, 760)
    height: Math.min(parent ? parent.height - 48 : 660, 660)
    padding: 0
    closePolicy: Dialog.CloseOnEscape

    property int activeTabIndex: 0 // 0 = Embedded Browser, 1 = Manual PHPSESSID
    property bool hasOpened: false

    onOpened: {
        hasOpened = true
        if (webLoader.item) {
            libraryStore.pixivAuthService.attachWebProfile(webLoader.item.profileObj)
            if (activeTabIndex === 0 && !libraryStore.pixivAuthService.signedIn) {
                webLoader.item.loadLogin()
            }
        }
    }

    Connections {
        target: libraryStore.pixivAuthService
        function onSessionChanged() {
            if (root.visible && libraryStore.pixivAuthService.signedIn) {
                statusMsg.text = "pixiv セッションを保存しました"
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
                spacing: 10

                Text {
                    text: "pixiv ログイン設定"
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    color: FolioTheme.onSurface
                }

                // Status badge
                Rectangle {
                    height: 24
                    width: statusRow.implicitWidth + 16
                    radius: 12
                    color: libraryStore.pixivAuthService.signedIn
                        ? Qt.rgba(FolioTheme.success.r, FolioTheme.success.g, FolioTheme.success.b, 0.14)
                        : FolioTheme.surfaceContainer
                    Row {
                        id: statusRow
                        anchors.centerIn: parent
                        spacing: 4
                        Text {
                            text: libraryStore.pixivAuthService.signedIn ? "ログイン中" : "未ログイン"
                            font.pixelSize: 11
                            font.weight: Font.Medium
                            color: libraryStore.pixivAuthService.signedIn ? FolioTheme.success : FolioTheme.onSurfaceVariant
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    visible: libraryStore.pixivAuthService.signedIn
                    text: "ログアウト"
                    font.pixelSize: 11
                    onClicked: {
                        libraryStore.pixivAuthService.signOut()
                        statusMsg.text = "pixiv セッションを削除しました"
                    }
                }

                Rectangle {
                    width: 30
                    height: 30
                    radius: 15
                    color: closePxMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                    MaterialIcon {
                        anchors.centerIn: parent
                        iconName: "close"
                        iconSize: 18
                        color: FolioTheme.onSurfaceVariant
                    }
                    MouseArea {
                        id: closePxMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.accept()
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

        // Method switcher
        Rectangle {
            Layout.fillWidth: true
            Layout.margins: 14
            Layout.bottomMargin: 8
            height: 38
            radius: 8
            color: FolioTheme.surfaceContainer
            border.width: 1
            border.color: FolioTheme.outlineVariant

            RowLayout {
                anchors.fill: parent
                anchors.margins: 3
                spacing: 3
                Repeater {
                    model: [
                        { idx: 0, label: "アプリ内ブラウザでログイン" },
                        { idx: 1, label: "PHPSESSID を手動入力" }
                    ]
                    delegate: Rectangle {
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 6
                        readonly property bool active: root.activeTabIndex === modelData.idx
                        color: active ? FolioTheme.surfaceContainerLowest : "transparent"
                        Text {
                            anchors.centerIn: parent
                            text: modelData.label
                            font.pixelSize: 12
                            font.weight: active ? Font.Medium : Font.Normal
                            color: active ? FolioTheme.onSurface : FolioTheme.onSurfaceVariant
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.activeTabIndex = modelData.idx
                        }
                    }
                }
            }
        }

        // Tab 0: Embedded QtWebEngine browser
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            spacing: 8
            visible: root.activeTabIndex === 0

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text {
                    text: "pixiv にログインすると自動的に PHPSESSID Cookie を安全に保存します。"
                    font.pixelSize: 12
                    color: FolioTheme.onSurfaceVariant
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Button {
                    text: "ログインページを開く"
                    font.pixelSize: 11
                    onClicked: if (webLoader.item) webLoader.item.loadLogin()
                }
                Button {
                    text: "Cookie を取り込む"
                    font.pixelSize: 11
                    onClicked: libraryStore.pixivAuthService.captureWebCookies()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 8
                border.width: 1
                border.color: FolioTheme.outlineVariant
                clip: true
                color: FolioTheme.surfaceContainerLowest

                Loader {
                    id: webLoader
                    anchors.fill: parent
                    active: root.hasOpened
                    sourceComponent: Item {
                        property alias profileObj: pixivProfile
                        function loadLogin() {
                            pixivWebView.url = "https://accounts.pixiv.net/login"
                        }

                        WebEngineProfile {
                            id: pixivProfile
                            storageName: "folio-pixiv"
                            offTheRecord: false
                            Component.onCompleted: {
                                libraryStore.pixivAuthService.attachWebProfile(pixivProfile)
                            }
                        }

                        WebEngineView {
                            id: pixivWebView
                            anchors.fill: parent
                            profile: pixivProfile
                            url: "https://accounts.pixiv.net/login"
                            onLoadingChanged: function(loadRequest) {
                                if (loadRequest.status === WebEngineView.LoadSucceededStatus) {
                                    libraryStore.pixivAuthService.captureWebCookies()
                                }
                            }
                        }
                    }
                }
            }
        }

        // Tab 1: Manual PHPSESSID input
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 20
            spacing: 12
            visible: root.activeTabIndex === 1

            Text {
                text: "ブラウザの開発者ツール（Application / Storage → Cookies → www.pixiv.net）から `PHPSESSID` の値を貼り付けて保存できます。"
                font.pixelSize: 12
                color: FolioTheme.onSurfaceVariant
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            TextField {
                id: manualSessionField
                Layout.fillWidth: true
                placeholderText: "例: 12345678_xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
                echoMode: TextInput.Password
                font.pixelSize: 13
                selectByMouse: true
                background: Rectangle {
                    radius: 8
                    color: FolioTheme.surfaceContainerLowest
                    border.width: parent.activeFocus ? 1.5 : 1
                    border.color: parent.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Button {
                    highlighted: true
                    text: "PHPSESSID を保存"
                    enabled: manualSessionField.text.trim().length > 0
                    onClicked: {
                        if (libraryStore.pixivAuthService.saveManualSessionId(manualSessionField.text)) {
                            manualSessionField.text = ""
                            statusMsg.text = "PHPSESSID を保存しました"
                        } else {
                            statusMsg.text = "PHPSESSID の形式が正しくありません"
                        }
                    }
                }
                Item { Layout.fillWidth: true }
            }

            Item { Layout.fillHeight: true }
        }

        // Footer
        Rectangle {
            Layout.fillWidth: true
            height: 52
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

                Text {
                    id: statusMsg
                    text: ""
                    font.pixelSize: 12
                    color: FolioTheme.onSurfaceVariant
                    Layout.fillWidth: true
                }

                Button {
                    text: "完了"
                    onClicked: root.accept()
                }
            }
        }
    }
}
