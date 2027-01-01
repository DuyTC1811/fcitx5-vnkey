#!/usr/bin/env bash
set -euo pipefail

readonly OS_RELEASE_FILE="/etc/os-release"

declare -A distro

load_distro() {
    if [[ ! -r "$OS_RELEASE_FILE" ]]; then
        echo "KHÔNG ĐỌC ĐƯỢC $OS_RELEASE_FILE" >&2
        return 1
    fi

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
    echo "ID:               ${distro[id]}"
    echo "VERSION_ID:       ${distro[version_id]}"
    echo "VERSION_CODENAME: ${distro[version_codename]}"
}

main() {
    load_distro
    print_distro
}

main "$@"