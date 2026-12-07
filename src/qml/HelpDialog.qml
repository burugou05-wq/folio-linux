pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    title: "Folio の使い方"
    header: null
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
                    subtitle: "作品の保存場所とゴミ箱",
                    body: "取り込んだ画像ファイルとメタデータ（JSON）は `$XDG_DATA_HOME/Folio`（通常は `~/.local/share/Folio`）に整理して保存されます。削除した作品は30日間ゴミ箱に保持され、いつでも復元できます。"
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
                    subtitle: "ドラッグ＆ドロップ / 貼り付け (Ctrl+V)",
                    body: "ギャラリー画面に画像やフォルダ、または X / pixiv の URL をドロップできます。作品カードの上にドロップするとその作品にページを追加します。クリップボードの画像や URL は `Ctrl+V` で直接取り込めます。"
                },
                {
                    subtitle: "X (Twitter) / pixiv リンク取り込み",
                    body: "上部の「リンクから追加」または `Ctrl+Shift+L` から X のポストURLや pixiv の作品URLを入力すると、元画像と作者名・タイトル・出典URL・タグを自動取得します。"
                },
                {
                    subtitle: "pixiv ログイン（R-18 / 限定公開）",
                    body: "pixiv アカウント連携画面内のブラウザからログインするか、`PHPSESSID` を保存することでログイン必須の作品も取得できます。"
                }
            ]
        },
        {
            title: "検索とAI類似検索",
            icon: "search",
            heading: "検索構文とオンデバイスAI",
            items: [
                {
                    subtitle: "テキスト検索と項目指定（tag: / artist:）",
                    body: "タイトル・作者・タグ・色名を一括検索できます。`tag:風景`、`artist:作者名`、`character:キャラ名`、`series:原作名`、`color:青` のような項目指定検索にも対応しています。"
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
                    subtitle: "単ページ / 見開き / 縦スクロール & 綴じ方向",
                    body: "複数ページ作品は単ページ・見開き・縦スクロール表示を切り替えられます。見開きや単ページでは右綴じ（RTL）/ 左綴じ（LTR）も切り替え可能です。"
                },
                {
                    subtitle: "ズームとページ移動",
                    body: "ダブルクリックまたは `Ctrl + マウスホイール` でカーソル位置を基準に拡大・縮小、ドラッグでパン移動ができます。等倍表示時はマウスホイール・左右スワイプ・矢印キー・Space でページを送れます。"
                },
                {
                    subtitle: "ページ追記・並べ替え",
                    body: "ビューア画面に直接画像ファイルをドロップすると末尾にページを追加できます。右インスペクタからドラッグやボタンでページ順序や表紙を変更できます。"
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
                { subtitle: "Ctrl + I / Ctrl + V", body: "ファイルを選択して追加 / クリップボードの画像やURLを取り込み" },
                { subtitle: "Ctrl + Shift + L", body: "X / pixiv リンクから追加ダイアログを開く" },
                { subtitle: "Ctrl + F", body: "検索バーにフォーカス（ビューア内からも検索へ移動）" },
                { subtitle: "Ctrl + Z", body: "直前の削除やメタデータ編集を元に戻す" },
                { subtitle: "Ctrl + R / F5", body: "Google ドライブ同期を実行" },
                { subtitle: "F1 / Ctrl + ?", body: "使い方とショートカット（この画面）を開く" },
                { subtitle: "ギャラリー: 矢印 / Enter / Space / Delete", body: "選択移動 / 作品を開く / クイックプレビュー / 削除（Ctrl/Shift+クリックで複数選択）" },
                { subtitle: "Ctrl + ホイール（ギャラリー）", body: "サムネイル表示サイズを変更" },
                { subtitle: "Alt + ← / →", body: "閲覧履歴を戻る / 進む" },
                { subtitle: "ビューア: ← → / Space / PageUp・Down / Home・End", body: "ページ移動（単ページではホイールでもページ送り可）" },
                { subtitle: "ビューア: [ / ]", body: "前後の作品へ移動" },
                { subtitle: "Ctrl + + / - / 0（または 0）", body: "画像の拡大 / 縮小 / 倍率リセット" },
                { subtitle: "I / F / Esc", body: "インスペクタ切り替え / フルスクリーン切り替え / 解除・戻る" }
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
            Layout.preferredHeight: 52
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
                    id: catList
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 4
                    model: root.categories
                    delegate: Rectangle {
                        id: catDelegate
                        required property var modelData
                        required property int index
                        width: catList.width
                        height: 38
                        radius: 8
                        readonly property bool active: root.selectedCategory === catDelegate.index
                        color: active ? FolioTheme.primaryContainer : (catMa.containsMouse ? FolioTheme.hoverOverlay : "transparent")

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 10
                            spacing: 10

                            MaterialIcon {
                                iconName: catDelegate.modelData.icon
                                iconSize: 17
                                color: catDelegate.active ? FolioTheme.onPrimaryContainer : FolioTheme.onSurfaceVariant
                            }
                            Text {
                                text: catDelegate.modelData.title
                                font.pixelSize: 13
                                font.weight: catDelegate.active ? Font.Medium : Font.Normal
                                color: catDelegate.active ? FolioTheme.onPrimaryContainer : FolioTheme.onSurface
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        MouseArea {
                            id: catMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.selectedCategory = catDelegate.index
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
                            id: helpCard
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredHeight: itemInnerCol.implicitHeight + 24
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
                                    text: helpCard.modelData.subtitle
                                    font.pixelSize: 13
                                    font.weight: Font.Medium
                                    color: FolioTheme.onSurface
                                }
                                Text {
                                    text: helpCard.modelData.body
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
