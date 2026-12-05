import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    title: "Google ドライブ同期"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 48 : 560, 560)
    height: Math.min(parent ? parent.height - 48 : 620, 620)
    padding: 0
    closePolicy: Dialog.CloseOnEscape

    property bool showAdvancedConfig: !libraryStore.authService.configured

    onOpened: {
        clientIdField.text = libraryStore.authService.clientID
        clientSecretField.text = libraryStore.authService.clientSecret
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
                    text: "Google ドライブ同期"
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    color: FolioTheme.onSurface
                    Layout.fillWidth: true
                }

                Rectangle {
                    width: 30
                    height: 30
                    radius: 15
                    color: closeSyncMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                    MaterialIcon {
                        anchors.centerIn: parent
                        iconName: "close"
                        iconSize: 18
                        color: FolioTheme.onSurfaceVariant
                    }
                    MouseArea {
                        id: closeSyncMa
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

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: syncBodyCol.implicitHeight + 32
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: syncBodyCol
                width: parent.width - 40
                x: 20
                y: 16
                spacing: 14

                Text {
                    text: "自分の Google ドライブに作品データと画像ファイルを保存し、macOS / Windows / Android 版の Folio と双方向同期します。"
                    font.pixelSize: 12
                    color: FolioTheme.onSurfaceVariant
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                // Account card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: acctRow.implicitHeight + 24
                    radius: 10
                    color: FolioTheme.surfaceContainerLowest
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    RowLayout {
                        id: acctRow
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 12

                        Rectangle {
                            width: 38
                            height: 38
                            radius: 19
                            color: FolioTheme.surfaceContainerHigh
                            MaterialIcon {
                                anchors.centerIn: parent
                                iconName: libraryStore.authService.signedIn ? "cloud_done" : "cloud_off"
                                iconSize: 20
                                color: libraryStore.authService.signedIn ? FolioTheme.success : FolioTheme.onSurfaceVariant
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                text: libraryStore.authService.signedIn
                                    ? (libraryStore.authService.signedInName.length > 0
                                        ? libraryStore.authService.signedInName
                                        : "Google アカウント接続済み")
                                    : "Google アカウント未接続"
                                font.pixelSize: 13
                                font.weight: Font.Medium
                                color: FolioTheme.onSurface
                            }
                            Text {
                                visible: libraryStore.authService.signedInEmail.length > 0
                                text: libraryStore.authService.signedInEmail
                                font.pixelSize: 11
                                color: FolioTheme.onSurfaceVariant
                            }
                        }

                        Button {
                            visible: !libraryStore.authService.signedIn
                            highlighted: true
                            text: libraryStore.authService.authenticating ? "認証中..." : "Google でサインイン"
                            enabled: libraryStore.authService.configured && !libraryStore.authService.authenticating
                            onClicked: libraryStore.signInToGoogleDrive()
                        }

                        Button {
                            visible: libraryStore.authService.signedIn
                            text: "サインアウト"
                            enabled: !libraryStore.isSyncing
                            onClicked: libraryStore.signOutFromGoogleDrive()
                        }
                    }
                }

                // Sync controls when signed in
                Rectangle {
                    visible: libraryStore.authService.signedIn
                    Layout.fillWidth: true
                    implicitHeight: syncInfoCol.implicitHeight + 24
                    radius: 10
                    color: FolioTheme.surfaceContainerLowest
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    ColumnLayout {
                        id: syncInfoCol
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Text {
                                    text: "自動同期"
                                    font.pixelSize: 13
                                    color: FolioTheme.onSurface
                                }
                                Text {
                                    text: "変更時およびアプリ起動時に自動で同期します"
                                    font.pixelSize: 11
                                    color: FolioTheme.onSurfaceVariant
                                }
                            }
                            Switch {
                                checked: libraryStore.authService.autoSyncEnabled
                                onToggled: libraryStore.authService.autoSyncEnabled = checked
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: FolioTheme.outlineVariant
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "最終同期: " + (libraryStore.lastSyncedAtText.length > 0 ? libraryStore.lastSyncedAtText : "未実行")
                                font.pixelSize: 12
                                color: FolioTheme.onSurfaceVariant
                                Layout.fillWidth: true
                            }
                            Text {
                                text: "同期済み: " + libraryStore.syncedArtworkCount + " 作品"
                                font.pixelSize: 12
                                color: FolioTheme.onSurfaceVariant
                            }
                        }

                        // Sync progress / result line
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            visible: libraryStore.syncStatusMessage.length > 0 || libraryStore.isSyncing

                            BusyIndicator {
                                visible: libraryStore.isSyncing
                                running: libraryStore.isSyncing
                                implicitWidth: 18
                                implicitHeight: 18
                            }

                            Text {
                                text: libraryStore.syncStatusMessage
                                font.pixelSize: 12
                                color: libraryStore.syncStatusKind === "error"
                                    ? FolioTheme.danger
                                    : (libraryStore.syncStatusKind === "succeeded" ? FolioTheme.success : FolioTheme.onSurfaceVariant)
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Button {
                                visible: libraryStore.driveRootFolderUrl.length > 0
                                text: "Drive フォルダを開く"
                                font.pixelSize: 12
                                onClicked: libraryStore.openExternalUrl(libraryStore.driveRootFolderUrl)
                            }

                            Item { Layout.fillWidth: true }

                            Button {
                                highlighted: true
                                text: libraryStore.isSyncing ? "同期中..." : "今すぐ同期"
                                enabled: !libraryStore.isSyncing
                                onClicked: libraryStore.syncWithGoogleDrive(true)
                            }
                        }
                    }
                }

                // OAuth Client Config Toggle & Fields
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: oauthCol.implicitHeight + 20
                    radius: 10
                    color: FolioTheme.surfaceContainer
                    border.width: 1
                    border.color: FolioTheme.outlineVariant

                    ColumnLayout {
                        id: oauthCol
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "Google OAuth クライアント設定"
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                color: FolioTheme.onSurface
                                Layout.fillWidth: true
                            }
                            Text {
                                text: libraryStore.authService.configured ? "設定済み" : "未設定"
                                font.pixelSize: 11
                                color: libraryStore.authService.configured ? FolioTheme.success : FolioTheme.warning
                            }
                            Button {
                                text: root.showAdvancedConfig ? "隠す" : "編集"
                                font.pixelSize: 11
                                onClicked: root.showAdvancedConfig = !root.showAdvancedConfig
                            }
                        }

                        ColumnLayout {
                            visible: root.showAdvancedConfig
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                text: "Desktop / Installed App 用の Google OAuth Client ID を入力します（ビルド時未設定またはカスタム環境向け）。"
                                font.pixelSize: 11
                                color: FolioTheme.onSurfaceVariant
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            TextField {
                                id: clientIdField
                                Layout.fillWidth: true
                                placeholderText: "Google OAuth Client ID (.apps.googleusercontent.com)"
                                font.pixelSize: 12
                                selectByMouse: true
                                background: Rectangle {
                                    radius: 8
                                    color: FolioTheme.surfaceContainerLowest
                                    border.width: parent.activeFocus ? 1.5 : 1
                                    border.color: parent.activeFocus ? FolioTheme.focusAccent : FolioTheme.outlineVariant
                                }
                            }

                            TextField {
                                id: clientSecretField
                                Layout.fillWidth: true
                                placeholderText: "Client Secret（必要な場合）"
                                echoMode: TextInput.Password
                                font.pixelSize: 12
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
                                    text: "既定値に戻す"
                                    font.pixelSize: 11
                                    onClicked: {
                                        libraryStore.authService.resetToDefaultClientConfig()
                                        clientIdField.text = libraryStore.authService.clientID
                                        clientSecretField.text = libraryStore.authService.clientSecret
                                    }
                                }
                                Item { Layout.fillWidth: true }
                                Button {
                                    text: "設定を保存"
                                    font.pixelSize: 11
                                    onClicked: {
                                        libraryStore.authService.clientID = clientIdField.text
                                        libraryStore.authService.clientSecret = clientSecretField.text
                                    }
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
            height: 54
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
                Item { Layout.fillWidth: true }
                Button {
                    text: "閉じる"
                    onClicked: root.accept()
                }
            }
        }
    }
}
