#!/usr/bin/env bash
# addon/utils/telexkey-log.sh: loc log Fcitx5 chi con dong cua TelexKey, bo tien to dai, to mau.
#   tail -f telexkey.log | addon/utils/telexkey-log.sh
#   addon/utils/telexkey-log.sh < telexkey.log
# Tat mau: NO_COLOR=1 (tu tat khi khong in ra terminal).
#
#   D2026-12-27 21:04:23.454805 telexkey.cpp:121] [PHÍM] o   ->   21:04:23.454  [PHÍM] o
set -euo pipefail

if [[ -t 1 && -z "${NO_COLOR:-}" ]]; then
    E=$'\e'
    R="$E[0m" DIM="$E[2m" BOLD="$E[1m"
    CYAN="$E[1;36m" YELLOW="$E[33m" MAGENTA="$E[35m" BLUE="$E[34m" GREEN="$E[32m" RED="$E[1;31m"
else
    R="" DIM="" BOLD="" CYAN="" YELLOW="" MAGENTA="" BLUE="" GREEN="" RED=""
fi

exec sed -u -E -n \
    -e '/telexkey\.cpp:[0-9]+\] /!d' \
    -e "s/^([DIWE])[0-9-]+ ([0-9:]+\.[0-9]{3})[0-9]* telexkey\.cpp:[0-9]+\] /\1${DIM}\2${R}  /" \
    -e "s/\"([^\"]*)\"/\"${BOLD}\1${R}\"/g" \
    -e "s/\[PHÍM\] (.*)$/${CYAN}[PHÍM] \1${R}/" \
    -e "s/↳ NẠP-LẠI/↳ ${MAGENTA}NẠP-LẠI${R}/" \
    -e "s/↳ XỬ-LÝ/↳ ${BLUE}XỬ-LÝ${R}/" \
    -e "s/↳ SỬA/↳ ${YELLOW}SỬA${R}/" \
    -e "s/\[(ĐẶT-LẠI|KÍCH-HOẠT|KHỞI-ĐỘNG)\]/${GREEN}[\1]${R}/" \
    -e "/^[WE]/s/^[WE](.*)$/${RED}\1${R}/" \
    -e "s/^[DI]//" \
    -e p
