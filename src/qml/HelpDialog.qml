import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    title: "Folio の使い方"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 48 : 740, 740)
    height: Math.min(parent ? parent.height - 48 : 560, 560)
    padding: 0
    closePolicy: Dialog.CloseOnEscape

    property int selectedCategory: 0

    readonly property var categories: [
        {
            title: "はじめに",
            icon: "menu_book",
            heading: "Folio for Linux について",
            items: [
                {
                    subtitle: "作品の保存場所",
                    body: "取り込んだ画像ファイルとメタデータ（JSON）は `$XDG_DATA_HOME/Folio`（通常は `~/.local/share/Folio`）に整理して保存されます。元のファイルを移動・削除してもライブラリ内から消えません。"
                },
                {
                    subtitle: "クロスプラットフォーム互換",
                    body: "Folio macOS / Windows / Android と完全に同一のデータ形式を採用しています。Google ドライブ同期を使えば、すべての端末間で作品・タグ・お気に入り・削除履歴をそのまま共有できます。"
                }
            ]
        },
        {
            title: "作品の取り込み",
            icon: "add_photo_alternate",
            heading: "画像とURLの取り込み",
            items: [
                {
                    subtitle: "ドラッグ＆ドロップ / ファイル・フォルダ選択",
                    body: "ギャラリー画面に画像やフォルダをドロップすると、自然順（例: page_2 → page_10）に並び替えて取り込みダイアログが開きます。JPEG / PNG / WebP / GIF / AVIF / HEIC に対応しています。"
                },
                {
                    subtitle: "X (Twitter) / pixiv リンク取り込み",
                    body: "上部の「リンクから追加」または `Ctrl+Shift+L` から X のポストURLや pixiv の作品URLを入力すると、元画像と作者名・タイトル・出典URL・タグを自動取得します。"
                },
                {
                    subtitle: "pixiv ログイン（R-18 / 限定公開）",
                    body: "pixiv アカウント連携ダイアログ内のブラウザからログインするか、`PHPSESSID` を保存することでログイン必須の作品も取得できます。"
                }
            ]
        },
        {
            title: "検索とAI類似検索",
            icon: "search",
            heading: "検索構文とオンデバイスAI",
            items: [
                {
                    subtitle: "テキスト検索",
                    body: "タイトル、作者名、原作・シリーズ、キャラクター、タグ、メモ、色名（例: 青、パステル）を一括で検索できます。日本語の概念語（例: 夜空、着物、風景）による拡張検索にも対応します。"
                },
                {
                    subtitle: "AIビジュアル解析（ローカル処理）",
                    body: "画像の配色プロファイルと日本語 CLIP 埋め込みを端末内のみで計算します。外部サーバに画像が送信されることはありません。設定メニューから CLIP モデルを導入すると精度の高い意味検索・類似検索が利用できます。"
                },
                {
                    subtitle: "似たイラストを探す",
                    body: "作品を開いた状態の右インスペクタまたは上部HUDの「似たイラストを探す」を押すと、絵柄や色合いが近い作品をライブラリ全体から見つけ出します。"
                }
            ]
        },
        {
            title: "ビューア操作",
            icon: "zoom_in",
            heading: "イラスト・漫画ビューア",
            items: [
                {
                    subtitle: "単ページ / 縦スクロール切り替え",
                    body: "複数ページ作品（漫画や差分集）は、単ページ表示と縦スクロール表示をワンクリックで切り替えられます。"
                },
                {
                    subtitle: "ズームとページ移動",
                    body: "ダブルクリックまたは `Ctrl + マウスホイール` で拡大・縮小、ドラッグでパン移動ができます。等倍表示時は左右スワイプまたは矢印キーでページを送れます。"
                },
                {
                    subtitle: "ページ追記・並べ替え",
                    body: "ビューア画面に直接画像ファイルをドロップすると末尾にページを追加できます。右インスペクタから表紙の変更やページ順序の入れ替えが可能です。"
                }
            ]
        },
        {
            title: "Google ドライブ同期",
            icon: "cloud_sync",
            heading: "マルチデバイス同期の仕組み",
            items: [
                {
                    subtitle: "安全・シンプルな同期",
                    body: "同期はあなたの Google ドライブ上の「Folio Library」フォルダのみを使用します。他デバイスで削除した作品はトゥームストーン記録により安全に削除同期されます。"
                },
                {
                    subtitle: "自動同期",
                    body: "作品編集・追加の約2.5秒後およびアプリ起動時に自動でバックグラウンド同期を実行します。"
                }
            ]
        },
        {
            title: "キーボードショートカット",
            icon: "keyboard",
            heading: "Linux デスクトップ ショートカット",
            items: [
                { subtitle: "Ctrl + I", body: "ファイルを選択して作品を追加" },
                { subtitle: "Ctrl + Shift + L", body: "X / pixiv リンクから追加ダイアログを開く" },
                { subtitle: "Ctrl + F", body: "検索バーにフォーカス" },
                { subtitle: "Ctrl + R / F5", body: "Google ドライブ同期を実行" },
                { subtitle: "Alt + ← / →", body: "閲覧履歴を戻る / 進む" },
                { subtitle: "← / →（ビューア内）", body: "前のページ / 次のページへ移動" },
                { subtitle: "Ctrl + + / - / 0", body: "画像の拡大 / 縮小 / 倍率リセット" },
                { subtitle: "F", body: "フルスクリーン表示の切り替え" },
                { subtitle: "Esc", body: "フルスクリーン解除、またはギャラリーへ戻る" }
            ]
        }
    ]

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
                    text: "使い方とガイド"
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    color: FolioTheme.onSurface
                    Layout.fillWidth: true
                }

                Rectangle {
                    width: 30
                    height: 30
                    radius: 15
                    color: closeHelpMa.containsMouse ? FolioTheme.hoverOverlay : "transparent"
                    MaterialIcon {
                        anchors.centerIn: parent
                        iconName: "close"
                        iconSize: 18
                        color: FolioTheme.onSurfaceVariant
                    }
                    MouseArea {
                        id: closeHelpMa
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

        // Split Body
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Left Category Rail
            Rectangle {
                Layout.preferredWidth: 210
                Layout.fillHeight: true
                color: FolioTheme.surfaceContainer

                ListView {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 4
                    model: root.categories
                    delegate: Rectangle {
                        required property var modelData
                        required property int index
                        width: ListView.view.width
                        height: 38
                        radius: 8
                        readonly property bool active: root.selectedCategory === index
                        color: active ? FolioTheme.primaryContainer : (catMa.containsMouse ? FolioTheme.hoverOverlay : "transparent")

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 10
                            spacing: 10

                            MaterialIcon {
                                iconName: modelData.icon
                                iconSize: 17
                                color: active ? FolioTheme.onPrimaryContainer : FolioTheme.onSurfaceVariant
                            }
                            Text {
                                text: modelData.title
                                font.pixelSize: 13
                                font.weight: active ? Font.Medium : Font.Normal
                                color: active ? FolioTheme.onPrimaryContainer : FolioTheme.onSurface
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        MouseArea {
                            id: catMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.selectedCategory = index
                        }
                    }
                }

                Rectangle {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 1
                    color: FolioTheme.outlineVariant
                }
            }

            // Right Help Content
            Flickable {
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: width
                contentHeight: helpContentCol.implicitHeight + 36
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                ColumnLayout {
                    id: helpContentCol
                    width: parent.width - 40
                    x: 20
                    y: 18
                    spacing: 12

                    readonly property var currentCat: root.categories[root.selectedCategory]

                    Text {
                        text: helpContentCol.currentCat.heading
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        color: FolioTheme.onSurface
                    }

                    Repeater {
                        model: helpContentCol.currentCat.items
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: itemInnerCol.implicitHeight + 24
                            radius: 10
                            color: FolioTheme.surfaceContainerLowest
                            border.width: 1
                            border.color: FolioTheme.outlineVariant

                            ColumnLayout {
                                id: itemInnerCol
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 4

                                Text {
                                    text: modelData.subtitle
                                    font.pixelSize: 13
                                    font.weight: Font.Medium
                                    color: FolioTheme.onSurface
                                }
                                Text {
                                    text: modelData.body
                                    font.pixelSize: 12
                                    color: FolioTheme.onSurfaceVariant
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                    lineHeight: 1.35
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
