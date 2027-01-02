#!/usr/bin/env bash
# install.sh — Cai dat bo go tieng Viet TelexKey cho nguoi dung cuoi, chay xong la go duoc.
#
# Cai bang mot lenh (khong can clone truoc):
#   curl -fsSL https://raw.githubusercontent.com/DuyTC1811/telexkey/main/install.sh | bash
#   curl -fsSL https://raw.githubusercontent.com/DuyTC1811/telexkey/main/install.sh | bash -s -- --update
#   curl -fsSL https://raw.githubusercontent.com/DuyTC1811/telexkey/main/install.sh | bash -s -- --uninstall
# Hoac trong thu muc ma nguon:
#   ./install.sh              cai dat (hoi mat khau sudo khi can)
#   ./install.sh --update     lay ma nguon moi nhat, build va cai lai
#   ./install.sh --uninstall  go cai dat
#
# Viec script lam:
#   1. Cai Fcitx5 + git + cong cu build theo distro (Debian/Ubuntu, Fedora, Arch, openSUSE)
#   2. Lay ma nguon (dung thu muc chua script, hoac clone ve ~/.cache/fcitx5-telexkey),
#      build TelexKey ban Release va cai vao /usr
#   3. Dat bien moi truong cho Fcitx5 (neu chua co; Debian/Ubuntu: im-config, Fedora: imsettings)
#      va cho Fcitx5 tu chay khi dang nhap
#      Tren GNOME: cai va bat extension Input Method Panel (kimpanel) de hien "vi" tren thanh tren cung
#   4. Them TelexKey vao danh sach bo go cua Fcitx5, roi khoi dong lai Fcitx5
set -euo pipefail

# Ca script nam trong cac ham, chi chay o dong cuoi: tai qua curl bi dut giua chung thi khong chay gi.
REPO_URL="${TELEXKEY_REPO:-https://github.com/DuyTC1811/telexkey.git}"
REPO_REF="${TELEXKEY_REF:-main}"
SOURCE_CACHE="${XDG_CACHE_HOME:-${HOME}/.cache}/fcitx5-telexkey"
ROOT=""      # thu muc ma nguon, xac dinh trong main()
BUILD_DIR="" # ${ROOT}/build-release
PREFIX="/usr"
MANIFEST_DIR="${PREFIX}/share/fcitx5-telexkey"
MARKER="# Tao boi fcitx5-telexkey install.sh"

CONFIG_HOME="${XDG_CONFIG_HOME:-${HOME}/.config}"
PROFILE="${CONFIG_HOME}/fcitx5/profile"
# systemd doc /usr/lib, /etc va ~/.config/environment.d roi xep TAT CA file theo ten: bien trung nhau
# thi file co TEN XEP SAU thang, du nam o thu muc nao. Ubuntu co file trong /etc/environment.d dat
# bien IM cho IBus -> dat ten "99-zz-" de file cua TelexKey luon doc sau cung.
ENV_DIR="${CONFIG_HOME}/environment.d"
ENV_FILE="${ENV_DIR}/99-zz-fcitx5-telexkey.conf"
GTK_ENV_FILE="${ENV_DIR}/99-zz-gtk-im-fcitx.conf"
LEGACY_ENV_FILES=("${ENV_DIR}/90-fcitx5-telexkey.conf" "${ENV_DIR}/90-gtk-im-fcitx.conf") # ten cu, xep truoc file he thong
AUTOSTART_FILE="${CONFIG_HOME}/autostart/org.fcitx.Fcitx5.desktop"
STATE_DIR="${CONFIG_HOME}/fcitx5-telexkey" # ghi nho cau hinh cu de --uninstall tra lai
XINPUTRC="${HOME}/.xinputrc"                 # im-config (Debian/Ubuntu/Mint)
IM_CONFIG_PREVIOUS="${STATE_DIR}/im-config-previous"
IMSETTINGS_XINPUTRC="${CONFIG_HOME}/imsettings/xinputrc" # imsettings (Fedora)
IMSETTINGS_PREVIOUS="${STATE_DIR}/imsettings-previous"
KIMPANEL_UUID="kimpanel@kde.org"
KIMPANEL_URL="https://extensions.gnome.org/extension/261/kimpanel/"

info() { printf '\033[1;34m==>\033[0m %s\n' "$*"; }
warn() { printf '\033[1;33m[!]\033[0m %s\n' "$*" >&2; }
die() {
    printf '\033[1;31m[x]\033[0m %s\n' "$*" >&2
    exit 1
}

# ---------------------------------------------------------------------------
# 1. GOI PHU THUOC
# ---------------------------------------------------------------------------
detect_distro() {
    local id="" like=""
    if [[ -r /etc/os-release ]]; then
        # shellcheck disable=SC1091
        id="$(. /etc/os-release && echo "${ID:-}")"
        like="$(. /etc/os-release && echo "${ID_LIKE:-}")"
    fi
    case " ${id} ${like} " in
        *" debian "* | *" ubuntu "*) echo debian ;;
        *" fedora "* | *" rhel "*) echo fedora ;;
        *" arch "*) echo arch ;;
        *" suse "* | *" opensuse "*) echo opensuse ;; # Tumbleweed, Leap, Slowroll
        *) echo unknown ;;
    esac
}

install_deps() {
    local distro
    distro="$(detect_distro)"
    info "Cai Fcitx5 va cong cu build (${distro})..."
    case "${distro}" in
        debian)
            sudo apt-get update -qq
            sudo apt-get install -y --no-install-recommends \
                fcitx5 fcitx5-config-qt fcitx5-frontend-gtk3 fcitx5-frontend-qt5 \
                git ca-certificates cmake make g++ pkg-config libfcitx5core-dev libfcitx5utils-dev fcitx5-modules-dev
            # Khong co tren ban cu: cai rieng, thieu thi bo qua
            local pkg
            for pkg in fcitx5-frontend-gtk4 fcitx5-frontend-qt6; do
                sudo apt-get install -y --no-install-recommends "${pkg}" >/dev/null 2>&1 ||
                    warn "Khong cai duoc ${pkg} (bo qua)"
            done
            ;;
        fedora)
            sudo dnf install -y fcitx5 fcitx5-gtk fcitx5-qt fcitx5-configtool fcitx5-devel git cmake make gcc-c++
            ;;
        arch)
            sudo pacman -S --needed --noconfirm fcitx5 fcitx5-gtk fcitx5-qt fcitx5-configtool git cmake make gcc
            ;;
        opensuse)
            # Goi -devel cua fcitx5 cai theo "cmake(Fcitx5Core)": openSUSE tu sinh ten nay cho goi
            # co file CMake, khoi phai doan ten goi.
            sudo zypper --non-interactive install --no-recommends \
                fcitx5 git cmake make gcc-c++ 'cmake(Fcitx5Core)' 'cmake(Fcitx5Utils)'
            local pkg
            for pkg in fcitx5-gtk3 fcitx5-gtk4 fcitx5-qt5 fcitx5-qt6 fcitx5-configtool; do
                sudo zypper --non-interactive install --no-recommends "${pkg}" >/dev/null 2>&1 ||
                    warn "Khong cai duoc ${pkg} (bo qua)"
            done
            ;;
        *)
            die "Distro chua duoc ho tro. Hay tu cai: fcitx5, goi -dev/-devel cua fcitx5, cmake, g++ >= 13; roi chay lai voi SKIP_DEPS=1"
            ;;
    esac
}

check_compiler() {
    # `make`: CMake sinh Makefile. Ubuntu cai "cmake" voi --no-install-recommends thi KHONG keo theo make.
    local tool
    for tool in cmake make; do
        command -v "${tool}" >/dev/null 2>&1 ||
            die "Khong tim thay ${tool}. Ubuntu/Debian: sudo apt install ${tool}  (roi chay lai lenh cai)"
    done
    local cxx="${CXX:-g++}"
    command -v "${cxx}" >/dev/null 2>&1 || die "Khong tim thay ${cxx}"
    local major
    major="$("${cxx}" -dumpversion | cut -d. -f1)"
    if ((major < 13)); then
        die "Can g++ >= 13 (C++23), may ban co ${cxx} ${major}. Ubuntu 22.04: cai g++-13 tu PPA ubuntu-toolchain-r/test roi chay lai voi CXX=g++-13"
    fi
}

# ---------------------------------------------------------------------------
# 2. MA NGUON + BUILD + CAI
# ---------------------------------------------------------------------------
# Chay ./install.sh trong repo -> dung luon thu muc do. Chay qua curl | bash -> khong co file
# script tren dia, phai clone repo ve.
local_source_dir() {
    local self="${BASH_SOURCE[0]:-}"
    [[ -n "${self}" && -f "${self}" ]] || return 1
    local dir
    dir="$(cd "$(dirname "${self}")" && pwd)"
    [[ -f "${dir}/CMakeLists.txt" && -d "${dir}/core" && -d "${dir}/addon" ]] || return 1
    echo "${dir}"
}

fetch_source() {
    command -v git >/dev/null 2>&1 || die "Can git de tai ma nguon"
    if [[ -d "${SOURCE_CACHE}/.git" ]]; then
        info "Cap nhat ma nguon (${REPO_REF}) trong ${SOURCE_CACHE}..."
        git -C "${SOURCE_CACHE}" fetch --quiet --depth 1 origin "${REPO_REF}"
        git -C "${SOURCE_CACHE}" checkout --quiet --force FETCH_HEAD
    else
        info "Tai ma nguon ${REPO_URL} (${REPO_REF}) ve ${SOURCE_CACHE}..."
        rm -rf "${SOURCE_CACHE}"
        mkdir -p "$(dirname "${SOURCE_CACHE}")"
        git clone --quiet --depth 1 --branch "${REPO_REF}" "${REPO_URL}" "${SOURCE_CACHE}"
    fi
}

# Ban clone cua nguoi dung: chi fast-forward, khong de len thay doi chua commit.
pull_local_source() {
    if [[ ! -d "${ROOT}/.git" ]]; then
        warn "${ROOT} khong phai git repo: build lai ma nguon hien co"
        return
    fi
    info "Cap nhat ma nguon trong ${ROOT} (git pull --ff-only)..."
    git -C "${ROOT}" pull --quiet --ff-only ||
        die "Khong cap nhat duoc (co thay doi chua commit hoac nhanh da re khac). Hay tu xu ly roi chay lai."
}

# $1 = "update": lay ban moi nhat truoc khi build.
resolve_source() {
    if ROOT="$(local_source_dir)"; then
        info "Dung ma nguon tai ${ROOT}"
        if [[ "${1:-}" == update ]]; then
            pull_local_source
        fi
    else
        fetch_source
        ROOT="${SOURCE_CACHE}"
    fi
    BUILD_DIR="${ROOT}/build-release"
}

# Bao cho GNOME/GTK biet co icon moi trong hicolor (Icon=telexkey), khong can dang nhap lai.
refresh_icon_cache() {
    local dir="${PREFIX}/share/icons/hicolor"
    if [[ -d "${dir}" ]] && command -v gtk-update-icon-cache >/dev/null 2>&1; then
        sudo gtk-update-icon-cache -q -t -f "${dir}" || true
    fi
}

build_and_install() {
    info "Build TelexKey..."
    cmake -S "${ROOT}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release -DENABLE_TESTS=OFF \
        -DCMAKE_INSTALL_PREFIX="${PREFIX}" >/dev/null
    cmake --build "${BUILD_DIR}" -j"$(nproc)"

    info "Cai vao ${PREFIX} (can sudo)..."
    sudo cmake --install "${BUILD_DIR}"
    # Giu danh sach file da cai de --uninstall van chay duoc khi da xoa thu muc build
    sudo install -Dm644 "${BUILD_DIR}/install_manifest.txt" "${MANIFEST_DIR}/install_manifest.txt"
    # Ghi lai ban da cai (commit git) de --update bao "cu -> moi"
    git -C "${ROOT}" rev-parse --short HEAD 2>/dev/null | sudo tee "${MANIFEST_DIR}/version" >/dev/null || true
    refresh_icon_cache
}

# ---------------------------------------------------------------------------
# 3. MOI TRUONG + TU CHAY
# ---------------------------------------------------------------------------
# Ban cu dat ten "90-": doi sang ten moi de khong bi file he thong ghi de (chi file script tao).
rename_legacy_env_files() {
    local old new
    for old in "${LEGACY_ENV_FILES[@]}"; do
        [[ -f "${old}" ]] && grep -qxF "${MARKER}" "${old}" || continue
        case "${old}" in
            *gtk-im*) new="${GTK_ENV_FILE}" ;;
            *) new="${ENV_FILE}" ;;
        esac
        mv -f "${old}" "${new}"
        info "Doi ten ${old} -> ${new}"
        NEED_RELOGIN=1
    done
}

# Bao file he thong nao cung dat bien IM (vi du Ubuntu dat ibus): file cua TelexKey doc sau nen thang.
report_system_im_env() {
    local f
    for f in /usr/lib/environment.d/*.conf /usr/local/lib/environment.d/*.conf /etc/environment.d/*.conf; do
        [[ -f "${f}" ]] && grep -qE '^[[:space:]]*(export[[:space:]]+)?(GTK_IM_MODULE|QT_IM_MODULES?|XMODIFIERS)=' "${f}" || continue
        info "${f} cung dat bien bo go; ${ENV_DIR}/99-zz-* doc sau nen gia tri fcitx thang"
    done
}

# Bien moi truong de app goi Fcitx5. GTK_IM_MODULE dat rieng trong setup_gtk_im_module.
setup_environment() {
    rename_legacy_env_files
    report_system_im_env
    if [[ -f "${ENV_FILE}" ]]; then
        return
    fi
    if [[ "${XMODIFIERS:-}" == "@im=fcitx" && "${QT_IM_MODULE:-}" == "fcitx" ]]; then
        info "Bien moi truong Fcitx5 da co san, khong doi"
        return
    fi
    info "Dat bien moi truong Fcitx5: ${ENV_FILE}"
    mkdir -p "$(dirname "${ENV_FILE}")"
    {
        echo "${MARKER}"
        echo "XMODIFIERS=@im=fcitx"
        echo "QT_IM_MODULE=fcitx"
        echo "SDL_IM_MODULE=fcitx"
    } >"${ENV_FILE}"
    NEED_RELOGIN=1
}

# App GTK noi thang voi Fcitx5 (frontend dbus) thay vi qua gnome-shell (frontend ibus).
# Nho vay bo go biet ten app (vi du org.gnome.Terminal) va app bat KeyEventOrderFix:
# Backspace gia va chu commit den app dung thu tu, nen terminal GTK go dung.
# Ghi file rieng (khong gop vao ENV_FILE) vi ENV_FILE bi bo qua khi im-config da dat bien.
setup_gtk_im_module() {
    if [[ -f "${GTK_ENV_FILE}" || "${GTK_IM_MODULE:-}" == "fcitx" ]]; then
        return
    fi
    info "Cho app GTK noi thang voi Fcitx5: ${GTK_ENV_FILE}"
    mkdir -p "$(dirname "${GTK_ENV_FILE}")"
    {
        echo "${MARKER}"
        echo "# App GTK noi thang voi Fcitx5 (frontend dbus) thay vi qua gnome-shell"
        echo "GTK_IM_MODULE=fcitx"
    } >"${GTK_ENV_FILE}"
    NEED_RELOGIN=1
}

# Debian/Ubuntu co im-config: luc dang nhap no dat bien IM theo ~/.xinputrc. Ubuntu 26 bo qua
# environment.d ben tren va de GNOME dat ibus (XMODIFIERS=@im=ibus, khong co GTK_IM_MODULE);
# chon fcitx5 trong im-config thi phien dang nhap co GTK_IM_MODULE=fcitx.
current_im_config() {
    [[ -r "${XINPUTRC}" ]] || return 0 # chua co ~/.xinputrc: rong
    sed -n 's/^run_im //p' "${XINPUTRC}" | head -1
}

setup_im_config() {
    command -v im-config >/dev/null 2>&1 || return 0
    local previous
    previous="$(current_im_config)"
    [[ "${previous}" == "fcitx5" ]] && return 0
    info "Chon Fcitx5 trong im-config: ${XINPUTRC}"
    if ! im-config -n fcitx5; then
        warn "im-config khong ghi duoc ${XINPUTRC} (file tu sua tay?). Hay tu chay: im-config -n fcitx5"
        return 0
    fi
    # Nho che do cu de --uninstall tra lai; REMOVE = truoc do chua co ~/.xinputrc
    mkdir -p "${STATE_DIR}"
    echo "${previous:-REMOVE}" >"${IM_CONFIG_PREVIOUS}"
    NEED_RELOGIN=1
}

restore_im_config() {
    [[ -f "${IM_CONFIG_PREVIOUS}" ]] || return 0
    if command -v im-config >/dev/null 2>&1 && [[ "$(current_im_config)" == "fcitx5" ]]; then
        local previous
        previous="$(cat "${IM_CONFIG_PREVIOUS}")"
        if im-config -n "${previous}"; then
            [[ "${previous}" == "REMOVE" ]] && info "Da xoa ${XINPUTRC}" || info "Tra im-config ve che do cu: ${previous}"
        fi
    fi
    rm -f "${IM_CONFIG_PREVIOUS}"
    rmdir "${STATE_DIR}" 2>/dev/null || true
}

# Fedora co imsettings: ~/.config/imsettings/xinputrc la link toi /etc/X11/xinit/xinput.d/<ten>.conf.
# imsettings tu tu choi GNOME ("Current desktop isn't supported by IMSettings"): khi do bo qua,
# bien moi truong van lay tu environment.d. Xfce, MATE, Cinnamon, KDE... thi nhan.
current_imsettings() {
    [[ -L "${IMSETTINGS_XINPUTRC}" ]] || return 0 # chua chon: rong
    basename "$(readlink "${IMSETTINGS_XINPUTRC}")" .conf
}

setup_imsettings() {
    command -v imsettings-switch >/dev/null 2>&1 || return 0
    local previous
    previous="$(current_imsettings)"
    [[ "${previous}" == "fcitx5" ]] && return 0
    if ! imsettings-switch -q fcitx5 >/dev/null 2>&1 || [[ "$(current_imsettings)" != "fcitx5" ]]; then
        info "IMSettings khong nhan desktop nay (vi du GNOME): dung bien moi truong trong environment.d"
        return 0
    fi
    info "Da chon Fcitx5 trong IMSettings: ${IMSETTINGS_XINPUTRC}"
    mkdir -p "${STATE_DIR}"
    echo "${previous:-REMOVE}" >"${IMSETTINGS_PREVIOUS}"
    NEED_RELOGIN=1
}

restore_imsettings() {
    [[ -f "${IMSETTINGS_PREVIOUS}" ]] || return 0
    if [[ "$(current_imsettings)" == "fcitx5" ]]; then
        local previous
        previous="$(cat "${IMSETTINGS_PREVIOUS}")"
        if [[ "${previous}" == "REMOVE" ]]; then
            rm -f "${IMSETTINGS_XINPUTRC}"
            info "Da xoa ${IMSETTINGS_XINPUTRC}"
        elif command -v imsettings-switch >/dev/null 2>&1 && imsettings-switch -q "${previous}"; then
            info "Tra IMSettings ve che do cu: ${previous}"
        fi
    fi
    rm -f "${IMSETTINGS_PREVIOUS}"
    rmdir "${STATE_DIR}" 2>/dev/null || true
}

setup_autostart() {
    if [[ -f /etc/xdg/autostart/org.fcitx.Fcitx5.desktop || -f "${AUTOSTART_FILE}" ]]; then
        return
    fi
    local src="${PREFIX}/share/applications/org.fcitx.Fcitx5.desktop"
    if [[ ! -f "${src}" ]]; then
        warn "Khong thay ${src}: hay tu them Fcitx5 vao danh sach tu chay"
        return
    fi
    info "Cho Fcitx5 tu chay khi dang nhap: ${AUTOSTART_FILE}"
    mkdir -p "$(dirname "${AUTOSTART_FILE}")"
    {
        cat "${src}"
        echo "${MARKER}"
    } >"${AUTOSTART_FILE}"
}

# GNOME khong co khay he thong: Fcitx5 chi hien bo go dang dung (vi du "vi") tren thanh tren
# cung qua extension Input Method Panel (kimpanel). Cai goi cua distro neu co, roi bat no.
kimpanel_installed() {
    [[ -d "${HOME}/.local/share/gnome-shell/extensions/${KIMPANEL_UUID}" ||
        -d "/usr/share/gnome-shell/extensions/${KIMPANEL_UUID}" ]]
}

install_kimpanel_package() {
    case "$(detect_distro)" in
        debian) sudo apt-get install -y --no-install-recommends gnome-shell-extension-kimpanel >/dev/null 2>&1 ;;
        fedora) sudo dnf install -y gnome-shell-extension-kimpanel >/dev/null 2>&1 ;;
        opensuse) sudo zypper --non-interactive install gnome-shell-extension-kimpanel >/dev/null 2>&1 ;;
        *) return 1 ;;
    esac
}

# Bat extension bang gsettings: dung duoc ca khi GNOME Shell chua nap extension vua cai
# (tren Wayland phai dang nhap lai moi nap), khac voi `gnome-extensions enable`.
enable_gnome_extension() {
    local uuid="$1" enabled
    enabled="$(gsettings get org.gnome.shell enabled-extensions)"
    if [[ "${enabled}" == *"'${uuid}'"* ]]; then
        return 1
    fi
    if [[ "${enabled}" == "@as []" || "${enabled}" == "[]" ]]; then
        enabled="['${uuid}']"
    else
        enabled="${enabled%]}, '${uuid}']"
    fi
    gsettings set org.gnome.shell enabled-extensions "${enabled}"
}

setup_kimpanel() {
    if [[ "${XDG_CURRENT_DESKTOP:-}" != *GNOME* ]] || ! command -v gsettings >/dev/null 2>&1; then
        return
    fi
    if ! kimpanel_installed; then
        if [[ "${SKIP_DEPS:-0}" == 1 ]] || ! install_kimpanel_package || ! kimpanel_installed; then
            warn "Chua cai duoc extension Input Method Panel: tu cai tai ${KIMPANEL_URL}"
            return
        fi
        info "Da cai extension Input Method Panel (hien bo go tren thanh tren cung)"
        NEED_RELOGIN=1
    fi
    if enable_gnome_extension "${KIMPANEL_UUID}"; then
        info "Da bat extension Input Method Panel"
    fi
    if [[ "$(gsettings get org.gnome.shell disable-user-extensions)" == "true" ]]; then
        warn "GNOME dang tat moi extension: bat lai trong ung dung Extensions de thay bo go tren thanh tren cung"
    fi
}

# ---------------------------------------------------------------------------
# 4. THEM TELEXKEY VAO DANH SACH BO GO
# ---------------------------------------------------------------------------
# Fcitx5 ghi de profile khi thoat -> phai tat Fcitx5 truoc khi sua.
stop_fcitx5() {
    if pgrep -x fcitx5 >/dev/null 2>&1; then
        pkill -x fcitx5 || true
        local i
        for i in $(seq 1 50); do
            pgrep -x fcitx5 >/dev/null 2>&1 || return 0
            sleep 0.1
        done
        warn "Fcitx5 chua tat han"
    fi
}

# Them telexkey vao nhom dau tien cua profile; tao profile moi neu chua co.
add_telexkey_to_profile() {
    local profile="$1"
    if [[ -f "${profile}" ]] && grep -qx 'Name=telexkey' "${profile}"; then
        return 1 # da co
    fi
    mkdir -p "$(dirname "${profile}")"
    if [[ ! -f "${profile}" ]]; then
        local layout
        layout="$(detect_layout)"
        cat >"${profile}" <<EOF
[Groups/0]
Name=Default
Default Layout=${layout}
DefaultIM=telexkey

[Groups/0/Items/0]
Name=keyboard-${layout}
Layout=

[Groups/0/Items/1]
Name=telexkey
Layout=

[GroupOrder]
0=Default
EOF
        return 0
    fi
    # Chi so tiep theo trong Groups/0 (bo go dau tien la ban phim, giu nguyen)
    local next
    next="$(grep -oE '^\[Groups/0/Items/[0-9]+\]' "${profile}" | grep -oE '[0-9]+' | sort -n | tail -1)"
    next=$((${next:--1} + 1))
    printf '\n[Groups/0/Items/%d]\nName=telexkey\nLayout=\n' "${next}" >>"${profile}"
    return 0
}

detect_layout() {
    local layout=""
    if command -v localectl >/dev/null 2>&1; then
        layout="$(localectl status 2>/dev/null | awk -F': ' '/X11 Layout/ {print $2}' | cut -d, -f1)"
    fi
    echo "${layout:-us}"
}

start_fcitx5() {
    if [[ -z "${WAYLAND_DISPLAY:-}" && -z "${DISPLAY:-}" ]]; then
        warn "Khong o phien do hoa: Fcitx5 se chay o lan dang nhap sau"
        return
    fi
    info "Khoi dong lai Fcitx5..."
    fcitx5 -d --replace >/dev/null 2>&1 || warn "Khong khoi dong duoc Fcitx5, hay dang xuat roi dang nhap lai"
}

# ---------------------------------------------------------------------------
# GO CAI DAT
# ---------------------------------------------------------------------------
uninstall() {
    local manifest="${MANIFEST_DIR}/install_manifest.txt"
    if [[ -f "${manifest}" ]]; then
        info "Xoa cac file da cai..."
        xargs -r -d '\n' sudo rm -f <"${manifest}"
        sudo rm -rf "${MANIFEST_DIR}"
        refresh_icon_cache
    else
        warn "Khong thay ${manifest}: TelexKey chua duoc cai bang script nay"
    fi
    local f
    for f in "${ENV_FILE}" "${GTK_ENV_FILE}" "${LEGACY_ENV_FILES[@]}" "${AUTOSTART_FILE}"; do
        if [[ -f "${f}" ]] && grep -qxF "${MARKER}" "${f}"; then
            rm -f "${f}"
            info "Da xoa ${f}"
        fi
    done
    restore_im_config
    restore_imsettings
    if pgrep -x fcitx5 >/dev/null 2>&1; then
        start_fcitx5
    fi
    rm -rf "${SOURCE_CACHE}"
    info "Da go TelexKey. (Muc telexkey trong danh sach bo go cua Fcitx5 se tu bi bo qua.)"
}

usage() {
    cat <<'EOF'
Cach dung: install.sh [--update | --uninstall | --help]
  (khong tham so)  cai dat TelexKey va cau hinh Fcitx5
  --update         lay ma nguon moi nhat, build va cai lai
  --uninstall      go cai dat
EOF
}

install_telexkey() {
    NEED_RELOGIN=0
    [[ "${SKIP_DEPS:-0}" == 1 ]] || install_deps
    check_compiler
    resolve_source
    build_and_install
    setup_environment
    setup_gtk_im_module
    setup_im_config
    setup_imsettings
    setup_autostart
    setup_kimpanel

    stop_fcitx5
    if add_telexkey_to_profile "${PROFILE}"; then
        info "Da them TelexKey vao danh sach bo go"
    fi
    start_fcitx5

    echo
    info "ĐÃ CÀI XONG! NHẤN Ctrl+Space ĐỂ BẬT/TẮT TIẾNG VIỆT (GÕ Telex: Vieetj -> Việt)."
    if ((NEED_RELOGIN)); then
        warn "LẦN ĐẦU CÀI ĐẶT: HÃY ĐĂNG XUẤT RỒI ĐĂNG NHẬP LẠI ĐỂ APP NHẬN BIẾN MÔI TRƯỜNG MỚI"
    fi
}

# Da cai roi: khong cai lai goi he thong, khong dong vao cau hinh; chi build ban moi va cai de len.
update_telexkey() {
    if [[ ! -f "${MANIFEST_DIR}/install_manifest.txt" ]]; then
        warn "TelexKey chua duoc cai bang script nay: chuyen sang cai dat day du"
        install_telexkey
        return
    fi
    check_compiler
    resolve_source update
    local old_version new_version
    old_version="$(cat "${MANIFEST_DIR}/version" 2>/dev/null || echo "?")"
    new_version="$(git -C "${ROOT}" rev-parse --short HEAD 2>/dev/null || echo "?")"
    build_and_install
    NEED_RELOGIN=0
    rename_legacy_env_files # may cai truoc khi script biet thu tu environment.d, im-config, imsettings
    setup_im_config
    setup_imsettings
    start_fcitx5
    echo
    info "Da cap nhat TelexKey: ${old_version} -> ${new_version}"
    if ((NEED_RELOGIN)); then
        warn "HÃY ĐĂNG XUẤT RỒI ĐĂNG NHẬP LẠI ĐỂ APP NHẬN BIẾN MÔI TRƯỜNG MỚI"
    fi
}

main() {
    [[ ${EUID} -ne 0 ]] || die "Dung chay bang sudo/root: script tu hoi sudo khi can (cau hinh cua ban nam trong \$HOME)"
    [[ $# -le 1 ]] || {
        usage >&2
        exit 1
    }
    case "${1:-}" in
        "") install_telexkey ;;
        --update) update_telexkey ;;
        --uninstall) uninstall ;;
        -h | --help) usage ;;
        *)
            usage >&2
            exit 1
            ;;
    esac
}

# Chay khi goi truc tiep (./install.sh) hoac qua pipe (curl | bash: BASH_SOURCE rong);
# khong chay khi bi `source` (de test tung ham).
if [[ -z "${BASH_SOURCE[0]:-}" || "${BASH_SOURCE[0]}" == "$0" ]]; then
    main "$@"
fi
