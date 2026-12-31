#!/usr/bin/env bash
# build-deb.sh — Build goi .deb tu monorepo fcitx5-telexkey.
# dpkg-buildpackage yeu cau thu muc debian/ nam o ROOT cua source tree,
# nen script nay copy packaging/debian -> debian/, build, roi don dep.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "${ROOT}"

cleanup() { rm -rf "${ROOT}/debian"; }
trap cleanup EXIT

# 1. Cai cong cu dong goi neu thieu
if ! command -v dpkg-buildpackage >/dev/null 2>&1; then
    echo "[deb] Cai devscripts + build-essential..."
    sudo apt-get update -qq
    sudo apt-get install -y --no-install-recommends \
        devscripts build-essential debhelper dpkg-dev
fi

# 2. Copy debian/ ra root (khong symlink — dpkg-source khong ua symlink)
rm -rf "${ROOT}/debian"
cp -r "${ROOT}/packaging/debian" "${ROOT}/debian"
chmod +x "${ROOT}/debian/rules"

# 3. Cai build-deps khai trong debian/control
if ! sudo apt-get build-dep -y "${ROOT}"; then
    echo "[deb] 'apt-get build-dep .' can dong 'deb-src' trong sources.list;"
    echo "[deb] fallback: cai truc tiep..."
    sudo apt-get install -y --no-install-recommends \
        cmake g++ debhelper extra-cmake-modules gettext \
        libfcitx5core-dev libfcitx5config-dev libfcitx5utils-dev
fi

# 4. Build (khong ky GPG: -us -uc; chi binary: -b)
dpkg-buildpackage -us -uc -b

# 5. Bao ket qua (debian/ se duoc trap EXIT don dep)
ARCH="$(dpkg-architecture -qDEB_HOST_ARCH)"
VER="$(dpkg-parsechangelog -l "${ROOT}/debian/changelog" -S Version)"
DEB="${ROOT}/../fcitx5-telexkey_${VER}_${ARCH}.deb"

echo
echo "[deb] Xong! Goi .deb:"
ls -1 "${DEB}" 2>/dev/null || ls -1 "${ROOT}/../"fcitx5-telexkey_*.deb
echo "[deb] Cai bang:  sudo apt install ${DEB}"