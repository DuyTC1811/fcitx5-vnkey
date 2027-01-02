#!/usr/bin/env bash
# build-deb.sh — Build goi .deb tu ma nguon telexkey, ket qua nam trong dist/.
#
#   ./build-deb.sh                 version lay tu packaging/debian/changelog
#   VERSION=0.2.0 ./build-deb.sh   ghi de version (workflow release dung tag v0.2.0)
#
# dpkg-buildpackage yeu cau thu muc debian/ nam o ROOT cua source tree,
# nen script nay copy packaging/debian -> debian/, build, roi don dep.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DIST="${ROOT}/dist"
cd "${ROOT}"

# sudo chi khi khong phai root (container CI chay bang root, khong co sudo)
SUDO=""
[[ ${EUID} -ne 0 ]] && SUDO="sudo"

cleanup() { rm -rf "${ROOT}/debian"; }
trap cleanup EXIT

# 1. Cai cong cu dong goi neu thieu
if ! command -v dpkg-buildpackage >/dev/null 2>&1; then
    echo "[deb] CÀI ĐẶT CÔNG CỤ ĐÓNG GÓI..."
    ${SUDO} apt-get update -qq
    ${SUDO} apt-get install -y --no-install-recommends \
        build-essential debhelper dpkg-dev
fi

# 2. Copy debian/ ra root (khong symlink — dpkg-source khong ua symlink)
rm -rf "${ROOT}/debian"
cp -r "${ROOT}/packaging/debian" "${ROOT}/debian"
chmod +x "${ROOT}/debian/rules"

# 3. Ghi de version neu co, vd "0.2.0" -> dong dau changelog "telexkey (0.2.0) ..."
if [[ -n "${VERSION:-}" ]]; then
    sed -i "1s/([^)]*)/(${VERSION})/" "${ROOT}/debian/changelog"
fi

# 4. Cai build-deps khai trong debian/control
if ! ${SUDO} apt-get build-dep -y "${ROOT}"; then
    echo "[deb] 'apt-get build-dep .' that bai; cai truc tiep..."
    ${SUDO} apt-get install -y --no-install-recommends \
        cmake make g++ debhelper extra-cmake-modules \
        libfcitx5core-dev libfcitx5config-dev libfcitx5utils-dev
fi

# 5. Build (khong ky GPG: -us -uc; chi binary: -b). Unit test chay trong dh_auto_test.
dpkg-buildpackage -us -uc -b

# 6. Gom .deb vao dist/ (dpkg-buildpackage ghi ra thu muc cha)
ARCH="$(dpkg-architecture -qDEB_HOST_ARCH)"
VER="$(dpkg-parsechangelog -l "${ROOT}/debian/changelog" -S Version)"
NAME="telexkey_${VER}_${ARCH}"
mkdir -p "${DIST}"
mv -f "${ROOT}/../${NAME}.deb" "${DIST}/"
rm -f "${ROOT}/../${NAME}.buildinfo" "${ROOT}/../${NAME}.changes" \
      "${ROOT}/../telexkey-dbgsym_${VER}_${ARCH}.ddeb"

echo
echo "[deb] Xong: ${DIST}/${NAME}.deb"
echo "[deb] Cai bang:  sudo apt install ${DIST}/${NAME}.deb"
