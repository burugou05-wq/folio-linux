# Folio for Linux

[Folio (macOS / Windows / Android)](https://github.com/burugou05-wq/Folio) のネイティブ Linux デスクトップ版です。C++20 と Qt 6 Quick (Material Design 3) で構築されており、Wayland / X11 の両環境で軽量に動作します。

## 主な機能

- **ギャラリー＆サイドバー分類**: すべて / お気に入り / オリジナル / 二次創作 / 複数ページ、さらに作品（原作・シリーズ）・キャラクター・作者・タグ別フィルタ、媒体フィルタ（すべて / イラスト / 漫画）、並べ替え（新しい順 / 古い順 / タイトル順 / 作者順）。
- **イラスト・漫画ビューア**: 単ページ表示・縦スクロール表示、ピンチ / `Ctrl+ホイール` / ダブルクリックズーム、パン移動、横スワイプ / キーボード送り、ドラッグ＆ドロップによるページ追加、ページ並べ替え・表紙変更。
- **X (Twitter) / pixiv リンク取り込み**: URL から高解像度画像とメタデータ（作者・タイトル・出典URL・タグ）を取得。アプリ内 `WebEngine` ログインまたは `PHPSESSID` 入力により pixiv ログイン限定作品にも対応。
- **オンデバイス AI ビジュアル・類似検索**: ローカル配色解析 + 日本語 CLIP (`AUXOUT-TEAM/clip-japanese-base-v2-onnx` + ONNX Runtime) による日本語意味検索および「似たイラストを探す」。
- **Google ドライブ 3方向同期**: macOS / Windows / Android 版 Folio と共通のフォーマットで作品・ページ・メタデータ・削除トゥームストーンを同期。

## インストール（Arch Linux / `yay`）

### 公式 GitHub pacman リポジトリから導入する場合（全世界から `yay` / `pacman` で導入・自動更新可）

初回のみ `/etc/pacman.conf` に `[folio-linux]` リポジトリを追加します：

```bash
printf '\n[folio-linux]\nSigLevel = Optional TrustAll\nServer = https://burugou05-wq.github.io/folio-linux/$arch\n' | sudo tee -a /etc/pacman.conf
yay -Sy folio-linux
```

またはセットアップスクリプト1行で導入できます：

```bash
bash <(curl -fsSL https://raw.githubusercontent.com/burugou05-wq/folio-linux/main/scripts/setup-pacman-repo.sh)
```

アイコンフォントおよびオンデバイス AI 推論を併用する場合：

```bash
yay -S folio-linux onnxruntime-cpu ttf-material-symbols-variable-git
```

### AUR から導入する場合（AUR 登録再開・公開後）

```bash
# ソースからビルドして導入
yay -S folio-linux

# ビルド済みバイナリを導入
yay -S folio-linux-bin

# 最新開発版を導入
yay -S folio-linux-git
```

### このリポジトリからローカル導入する場合（AUR 公開前でも可）

```bash
./scripts/install-yay-local.sh
```

または `makepkg` でビルド・インストール（GitHub リリースタグ公開後）：

```bash
cd packaging/arch
makepkg -si
```

## ソースからのビルド（一般の Linux ディストリビューション向け）

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

インストール：

```bash
sudo cmake --install build --prefix /usr
```

## リポジトリ・AUR 公開手順（メンテナー向け）

1. Google OAuth デスクトップクライアントを GitHub リポジトリ `burugou05-wq/folio-linux` の Repository Secrets (`FOLIO_GOOGLE_CLIENT_ID`, `FOLIO_GOOGLE_CLIENT_SECRET`) に登録します（ローカルのテスト・ビルド用にルート直下の gitignore 対象ファイル `oauth-defaults.json` でも指定できます）。
2. リモートを登録して push し、`v1.1.10` タグを作成すると [release.yml](.github/workflows/release.yml) が `folio-linux-1.1.10-linux-x86_64.tar.zst` と `SHA256SUMS.txt` を GitHub Releases に公開します：
   ```bash
   git remote add origin https://github.com/burugou05-wq/folio-linux.git
   git push -u origin main
   git tag v1.1.10
   git push origin v1.1.10
   ```
3. 公開リリースの SHA-256 を [packaging/arch/PKGBUILD](packaging/arch/PKGBUILD) および [packaging/arch-bin/PKGBUILD](packaging/arch-bin/PKGBUILD) に反映し、`.SRCINFO` を再生成して AUR へ push します：
   ```bash
   cd packaging/arch
   updpkgsums
   makepkg --printsrcinfo > .SRCINFO
   ```

## データ保存場所

- ライブラリ・設定: `$XDG_DATA_HOME/Folio`（通常 `~/.local/share/Folio`）
- サムネイル・AI キャッシュ: `$XDG_DATA_HOME/Folio/vision-cache.sqlite`
- 認証情報: システム Secret Service（`qtkeychain-qt6` 経由）

## ライセンス

[MIT License](LICENSE)
