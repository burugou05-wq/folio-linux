#!/usr/bin/env bash
set -euo pipefail

PACMAN_CONF="/etc/pacman.conf"
REPO_NAME="folio-linux"
REPO_SERVER='https://burugou05-wq.github.io/folio-linux/$arch'

if grep -qE "^\[${REPO_NAME}\]" "${PACMAN_CONF}"; then
  echo "[${REPO_NAME}] is already configured in ${PACMAN_CONF}."
else
  echo "Adding [${REPO_NAME}] repository to ${PACMAN_CONF}..."
  if [[ ${EUID} -eq 0 ]]; then
    printf '\n[%s]\nSigLevel = Optional TrustAll\nServer = %s\n' "${REPO_NAME}" "${REPO_SERVER}" >> "${PACMAN_CONF}"
  else
    printf '\n[%s]\nSigLevel = Optional TrustAll\nServer = %s\n' "${REPO_NAME}" "${REPO_SERVER}" | sudo tee -a "${PACMAN_CONF}" >/dev/null
  fi
fi

if [[ "${1:-}" == "--repo-only" ]]; then
  echo "Repository added. Run: yay -Sy folio-linux"
  exit 0
fi

if command -v yay >/dev/null 2>&1; then
  yay -Sy --needed folio-linux
else
  if [[ ${EUID} -eq 0 ]]; then
    pacman -Sy --needed folio-linux
  else
    sudo pacman -Sy --needed folio-linux
  fi
fi
