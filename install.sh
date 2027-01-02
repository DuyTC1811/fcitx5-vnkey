#!/usr/bin/env bash
set -euo pipefail

readonly OS_RELEASE_FILE="/etc/os-release"

readonly TELEXKEY_VERSION="0.1.0"
readonly TELEXKEY_ARCH="amd64"
readonly TELEXKEY_SHA256="41a687b0782970c27884af44e974e63d110e88fdf87b339b9a47ab32d56d6c9e"
readonly TELEXKEY_DEB="telexkey_${TELEXKEY_VERSION}_${TELEXKEY_ARCH}.deb"
readonly TELEXKEY_URL="https://github.com/DuyTC1811/telexkey/releases/download/v${TELEXKEY_VERSION}/${TELEXKEY_DEB}"

# Extension hiện bộ gõ đang dùng trên thanh trên cùng của GNOME
readonly KIMPANEL_UUID="kimpanel@kde.org"
readonly KIMPANEL_PACKAGE="gnome-shell-extension-kimpanel"
readonly KIMPANEL_REPO="https://github.com/wengxt/gnome-shell-extension-kimpanel"

# Cấu hình chỉ áp dụng cho user chạy script
readonly CONFIG_DIR="${XDG_CONFIG_HOME:-$HOME/.config}"
# systemd đọc mọi file environment.d theo thứ tự tên, file xếp sau thắng.
# "99-zz-" để không bị file trong /etc/environment.d đặt lại thành IBus.
readonly ENV_FILE="$CONFIG_DIR/environment.d/99-zz-telexkey.conf"
readonly LEGACY_ENV_FILE="$CONFIG_DIR/environment.d/90-telexkey.conf"
readonly PROFILE_FILE="$CONFIG_DIR/fcitx5/profile"
readonly AUTOSTART_FILE="$CONFIG_DIR/autostart/org.fcitx.Fcitx5.desktop"
readonly SOURCE_INSTALL_MANIFEST="/usr/share/telexkey/install_manifest.txt" # install.sh ghi ở đây

readonly IM_VARIABLES=(
    "XMODIFIERS=@im=fcitx"
    "GTK_IM_MODULE=fcitx"
    "QT_IM_MODULE=fcitx"
    "SDL_IM_MODULE=fcitx"
)

# Version tối thiểu, key là ID trong /etc/os-release
declare -A MIN_VERSIONS=(
    [debian]="13"
    [ubuntu]="24.04"
    [linuxmint]="22"
)

declare -A distro
temp_dir=""

info() { echo "==> $*"; }
warn() { echo "[!] $*" >&2; }

die() {
    echo "[x] $*" >&2
    exit 1
}

# ---------- Kiểm tra máy ----------

check_user() {
    ((EUID != 0)) || die "Không chạy bằng root/sudo: cấu hình bộ gõ nằm trong \$HOME của bạn"
}

check_source_install() {
    [[ ! -f "$SOURCE_INSTALL_MANIFEST" ]] ||
        die "Máy đã cài TelexKey từ mã nguồn. Hãy chạy install.sh --uninstall trước"
}

cleanup() {
    if [[ -n "$temp_dir" ]]; then
        rm -rf "$temp_dir"
    fi
}

load_distro() {
    [[ -r "$OS_RELEASE_FILE" ]] || die "Không đọc được $OS_RELEASE_FILE"

    local ID="" VERSION_ID="" VERSION_CODENAME=""
    # shellcheck source=/dev/null
    . "$OS_RELEASE_FILE"

    distro=(
        [id]="$ID"
        [version_id]="$VERSION_ID"
        [version_codename]="$VERSION_CODENAME"
    )
}

print_distro() {
    info "Distro: ${distro[id]} ${distro[version_id]} (${distro[version_codename]})"
}

check_distro() {
    local id="${distro[id]}"
    local version="${distro[version_id]}"
    local min_version="${MIN_VERSIONS[${id:-unknown}]:-}"

    [[ -n "$min_version" ]] || die "Distro chưa được hỗ trợ: ${id:-không rõ}"

    dpkg --compare-versions "$version" ge "$min_version" ||
        die "Cần $id $min_version trở lên, máy đang là ${version:-không rõ version}"
}

check_arch() {
    local arch
    arch="$(dpkg --print-architecture)"
    [[ "$arch" == "$TELEXKEY_ARCH" ]] ||
        die "Gói chỉ hỗ trợ $TELEXKEY_ARCH, máy đang là $arch"
}

# ---------- Tải và cài gói ----------

download_telexkey() {
    local deb_file="$1"
    command -v curl >/dev/null || die "Thiếu curl. Cài bằng: sudo apt install curl"

    info "Tải $TELEXKEY_URL"
    curl -fsSL --retry 3 -o "$deb_file" "$TELEXKEY_URL" || die "Tải thất bại"

    echo "$TELEXKEY_SHA256  $deb_file" | sha256sum --check --status ||
        die "Sai checksum, dừng cài đặt"
}

install_telexkey() {
    temp_dir="$(mktemp -d)"
    chmod 755 "$temp_dir" # để user _apt đọc được file .deb
    local deb_file="$temp_dir/$TELEXKEY_DEB"

    download_telexkey "$deb_file"

    info "Cài $TELEXKEY_DEB"
    sudo apt-get update
    # Gói gợi ý gồm im-config và các frontend để app GTK/Qt gõ được
    sudo apt-get install -y --install-recommends "$deb_file"
}

# ---------- Cấu hình Fcitx5 ----------

select_fcitx5() {
    info "Chọn Fcitx5 làm bộ gõ mặc định"
    im-config -n fcitx5 || warn "im-config lỗi, hãy tự chạy: im-config -n fcitx5"
}

write_environment() {
    info "Ghi biến môi trường: $ENV_FILE"
    mkdir -p "$(dirname "$ENV_FILE")"
    printf '%s\n' "${IM_VARIABLES[@]}" >"$ENV_FILE"
    rm -f "$LEGACY_ENV_FILE"
}

# "systemd --user" có thể vẫn sống sau khi đăng xuất và giữ giá trị cũ (hay gặp trên Ubuntu).
# Nạp thẳng giá trị mới vào đó để chỉ cần đăng nhập lại, không phải khởi động lại máy.
apply_environment() {
    info "Nạp biến môi trường vào phiên hiện tại"
    if ! systemctl --user daemon-reload ||
        ! dbus-update-activation-environment --systemd "${IM_VARIABLES[@]}"; then
        warn "Chưa nạp được, hãy khởi động lại máy thay vì chỉ đăng xuất"
    fi
}

enable_autostart() {
    local desktop_file="/usr/share/applications/org.fcitx.Fcitx5.desktop"

    if [[ -f /etc/xdg/autostart/org.fcitx.Fcitx5.desktop || -f "$AUTOSTART_FILE" ]]; then
        return
    fi
    if [[ ! -f "$desktop_file" ]]; then
        warn "Không thấy $desktop_file, hãy tự cho Fcitx5 chạy khi đăng nhập"
        return
    fi

    info "Cho Fcitx5 tự chạy khi đăng nhập"
    mkdir -p "$(dirname "$AUTOSTART_FILE")"
    cp "$desktop_file" "$AUTOSTART_FILE"
}

# Fcitx5 ghi đè profile khi thoát, nên phải tắt trước khi sửa
stop_fcitx5() {
    pkill -u "$EUID" -x fcitx5 || return 0

    for _ in {1..50}; do
        pgrep -u "$EUID" -x fcitx5 >/dev/null || return 0
        sleep 0.1
    done
    die "Không tắt được Fcitx5, hãy tắt tay rồi chạy lại"
}

start_fcitx5() {
    if [[ -n "${WAYLAND_DISPLAY:-}${DISPLAY:-}" ]]; then
        fcitx5 -d --replace >/dev/null 2>&1 || warn "Fcitx5 sẽ chạy ở lần đăng nhập sau"
    fi
}

keyboard_layout() {
    local XKBLAYOUT=""
    if [[ -r /etc/default/keyboard ]]; then
        # shellcheck source=/dev/null
        . /etc/default/keyboard
    fi
    XKBLAYOUT="${XKBLAYOUT%%,*}" # "us,vn" -> "us"
    echo "${XKBLAYOUT:-us}"
}

create_profile() {
    local layout
    layout="$(keyboard_layout)"

    mkdir -p "$(dirname "$PROFILE_FILE")"
    cat >"$PROFILE_FILE" <<CONF
[Groups/0]
Name=Default
Default Layout=$layout
DefaultIM=telexkey

[Groups/0/Items/0]
Name=keyboard-$layout
Layout=

[Groups/0/Items/1]
Name=telexkey
Layout=

[GroupOrder]
0=Default
CONF
}

# Giữ nguyên các bộ gõ đang có, thêm telexkey và đặt làm bộ gõ của Ctrl+Space
update_profile() {
    cp "$PROFILE_FILE" "$PROFILE_FILE.bak"

    if ! grep -qx "Name=telexkey" "$PROFILE_FILE"; then
        local item_count
        item_count="$(grep -c '^\[Groups/0/Items/[0-9]*\]$' "$PROFILE_FILE" || true)"
        printf '\n[Groups/0/Items/%d]\nName=telexkey\nLayout=\n' "$item_count" >>"$PROFILE_FILE"
    fi

    set_default_im
}

# Chỉ sửa section [Groups/0]: bỏ DefaultIM cũ (nếu có), ghi DefaultIM mới ngay dưới header
set_default_im() {
    awk '
        /^\[/ { in_group0 = ($0 == "[Groups/0]") }
        in_group0 && /^DefaultIM=/ { next }
        { print }
        $0 == "[Groups/0]" { print "DefaultIM=telexkey" }
    ' "$PROFILE_FILE" >"$PROFILE_FILE.tmp"
    mv "$PROFILE_FILE.tmp" "$PROFILE_FILE"
}

add_telexkey_to_fcitx5() {
    info "Thêm TelexKey vào danh sách bộ gõ"
    stop_fcitx5
    if [[ -s "$PROFILE_FILE" ]]; then
        update_profile
    else
        create_profile
    fi
    start_fcitx5
}

# ---------- Extension kimpanel (chỉ GNOME) ----------

is_gnome() {
    [[ "${XDG_CURRENT_DESKTOP:-}" == *GNOME* ]] && command -v gsettings >/dev/null
}

kimpanel_installed() {
    [[ -d "/usr/share/gnome-shell/extensions/$KIMPANEL_UUID" ||
        -d "$HOME/.local/share/gnome-shell/extensions/$KIMPANEL_UUID" ]]
}

# Mỗi bản kimpanel chỉ chạy với một số bản GNOME (shell-version trong metadata.json)
kimpanel_commit() {
    local gnome_version
    gnome_version="$(gnome-shell --version | grep -oE '[0-9]+' | head -n 1)"

    case "$gnome_version" in
        45 | 46 | 47) echo "7c7cbfd5362e1dcfb48dfc19814f9e66db445d09" ;;
        48 | 49 | 50) echo "ff828412608da89d8ede464c85649659a19a7650" ;;
        51) echo "b91a9778ab4e9f1f85c49c0650055698df1311bb" ;;
        *) return 1 ;;
    esac
}

build_kimpanel() {
    local source_dir="$temp_dir/kimpanel"
    local commit
    commit="$(kimpanel_commit)" || return 1

    info "Build kimpanel từ $KIMPANEL_REPO"
    sudo apt-get install -y git cmake make gettext zip unzip &&
        git clone --quiet "$KIMPANEL_REPO" "$source_dir" &&
        git -C "$source_dir" checkout --quiet "$commit" &&
        (cd "$source_dir" && bash install.sh >/dev/null)
}

install_kimpanel() {
    if apt-cache show "$KIMPANEL_PACKAGE" >/dev/null 2>&1; then
        sudo apt-get install -y "$KIMPANEL_PACKAGE"
    else
        build_kimpanel # Ví dụ: Ubuntu 24.04 không có gói này
    fi
}

enable_kimpanel() {
    local enabled
    enabled="$(gsettings get org.gnome.shell enabled-extensions)"

    case "$enabled" in
        *"'$KIMPANEL_UUID'"*) return ;;
        "@as []" | "[]") enabled="['$KIMPANEL_UUID']" ;;
        *) enabled="${enabled%]}, '$KIMPANEL_UUID']" ;;
    esac
    gsettings set org.gnome.shell enabled-extensions "$enabled"
}

setup_kimpanel() {
    is_gnome || return 0

    if ! kimpanel_installed; then
        info "Cài extension kimpanel"
        if ! install_kimpanel || ! kimpanel_installed; then
            warn "Chưa cài được kimpanel, hãy cài tại https://extensions.gnome.org/extension/261/kimpanel/"
            return
        fi
    fi

    info "Bật extension kimpanel"
    enable_kimpanel || warn "Chưa bật được kimpanel, hãy bật trong ứng dụng Extensions"
}

configure_fcitx5() {
    select_fcitx5
    write_environment
    apply_environment
    enable_autostart
    add_telexkey_to_fcitx5
}

main() {
    trap cleanup EXIT

    check_user
    load_distro
    print_distro
    check_distro
    check_arch
    check_source_install

    install_telexkey
    configure_fcitx5
    setup_kimpanel

    info "Xong! Đăng xuất rồi đăng nhập lại, sau đó nhấn Ctrl+Space để gõ tiếng Việt"
}

main "$@"
