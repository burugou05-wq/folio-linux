#!/usr/bin/env bash
set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
STAGING_DIR="$(mktemp -d /tmp/folio-linux-yay.XXXXXX)"
trap 'rm -rf "${STAGING_DIR}"' EXIT

if ! git -C "${REPO_DIR}" rev-parse --verify HEAD >/dev/null 2>&1; then
  echo "Error: ${REPO_DIR} must be a committed git repository first." >&2
  exit 1
fi

OAUTH_SRC="${REPO_DIR}/oauth-defaults.json"
OAUTH_SRC_LINE=""
OAUTH_SUM_LINE=""
OAUTH_COPY_CMD=""
if [[ -f "${OAUTH_SRC}" ]]; then
  cp "${OAUTH_SRC}" "${STAGING_DIR}/oauth-defaults.json"
  OAUTH_SRC_LINE="'oauth-defaults.json'"
  OAUTH_SUM_LINE="'SKIP'"
  OAUTH_COPY_CMD="  cp \"\${srcdir}/oauth-defaults.json\" \"\${srcdir}/folio-linux/oauth-defaults.json\""
fi

cat > "${STAGING_DIR}/PKGBUILD" <<EOF
# Local Arch package installer for folio-linux via yay -Bi
pkgname=folio-linux
pkgver=1.1.10
pkgrel=1
pkgdesc="Native illustration and manga library for Linux (C++20 / Qt 6 / Material Design 3)"
arch=('x86_64' 'aarch64')
url="https://github.com/burugou05-wq/folio-linux"
license=('MIT')
depends=(
  'qt6-base'
  'qt6-declarative'
  'qt6-webengine'
  'qt6-svg'
  'qt6-wayland'
  'qt6-imageformats'
  'kimageformats'
  'libavif'
  'qtkeychain-qt6'
  'exiv2'
  'libheif'
  'sqlite'
  'hicolor-icon-theme'
)
makedepends=(
  'cmake'
  'ninja'
  'pkgconf'
  'git'
)
optdepends=(
  'onnxruntime: on-device Japanese CLIP visual and semantic search inference'
  'sentencepiece: native SentencePiece tokenizer acceleration'
  'kimageformats: additional image format plugins (PSD, JXL, etc.)'
  'ttf-material-symbols-variable: Material Symbols Rounded UI icon font'
)
provides=('folio-linux')
conflicts=('folio-linux-bin' 'folio-linux-git')
source=("folio-linux::git+file://${REPO_DIR}" ${OAUTH_SRC_LINE})
sha256sums=('SKIP' ${OAUTH_SUM_LINE})

build() {
${OAUTH_COPY_CMD}
  cmake -B "\${srcdir}/build" -S "\${srcdir}/folio-linux" -G Ninja \\
    -DCMAKE_BUILD_TYPE=Release \\
    -DCMAKE_INSTALL_PREFIX=/usr \\
    -DFOLIO_BUILD_TESTS=ON
  cmake --build "\${srcdir}/build"
}

check() {
  QT_QPA_PLATFORM=offscreen ctest --test-dir "\${srcdir}/build" --output-on-failure
}

package() {
  DESTDIR="\${pkgdir}" cmake --install "\${srcdir}/build"
  install -Dm644 "\${srcdir}/folio-linux/LICENSE" "\${pkgdir}/usr/share/licenses/\${pkgname}/LICENSE"
}
EOF

cd "${STAGING_DIR}"
makepkg --printsrcinfo > .SRCINFO
# Install dependencies via yay (handles both official repos and AUR), then build and install via makepkg
DEPS=()
while IFS= read -r line; do
  case "${line}" in
    $'\tdepends = '*|$'\tmakedepends = '*)
      dep="${line#*= }"
      DEPS+=("${dep}")
      ;;
  esac
done < .SRCINFO
if [[ ${#DEPS[@]} -gt 0 ]]; then
  mapfile -t MISSING_DEPS < <(pacman -T "${DEPS[@]}" || true)
  if [[ ${#MISSING_DEPS[@]} -gt 0 ]]; then
    yay -S --needed --asdeps --noconfirm "${MISSING_DEPS[@]}"
  fi
fi
makepkg -fc </dev/null
PKG_FILES=("${STAGING_DIR}"/folio-linux-*.pkg.tar.zst)
if [[ -t 0 ]]; then
  sudo pacman -U "$@" "${PKG_FILES[@]}"
else
  sudo -S pacman -U "$@" "${PKG_FILES[@]}"
fi
