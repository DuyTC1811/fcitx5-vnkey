// addon/utils/log.h
// Log chung cho moi file cua addon, dung he thong log cua Fcitx5 (category "vnkey").
// Bat log debug:  fcitx5 -r --verbose=vnkey=5
//
//   VNKEY_DEBUG() << "key=" << key.toString();
//
// Core khong dung file nay: core thuan C++, khong phu thuoc Fcitx5.
// Chu nguoi dung go chi duoc ghi o muc Debug (mac dinh tat), khong ghi o Info tro len.
#pragma once

#include <string>

#include <fcitx-utils/log.h>

#include "engine.h"

namespace fcitx {
    class InputContext;
} // namespace fcitx

namespace vnkey {
    FCITX_DECLARE_LOG_CATEGORY(vnkey_log);

    // Mo ta surrounding text cua input context cho log: app co ho tro khong, con tro o dau,
    // va mot doan chu ngay truoc con tro (de doi chieu voi chu bo go nghi la dang hien).
    std::string describeSurrounding(fcitx::InputContext* ic);

    // Mo ta input context cho log: chuong trinh, frontend (ibus/dbus/wayland/xim...) va
    // cac kha nang quan trong cho go thang.
    std::string describeInputContext(const fcitx::InputContext* ic);

    // Ten de doc cua Action thay vi so.
    const char* actionName(engine::Action action);
} // namespace vnkey

#define VNKEY_DEBUG() FCITX_LOGC(::vnkey::vnkey_log, Debug)
#define VNKEY_INFO()  FCITX_LOGC(::vnkey::vnkey_log, Info)
#define VNKEY_WARN()  FCITX_LOGC(::vnkey::vnkey_log, Warn)
#define VNKEY_ERROR() FCITX_LOGC(::vnkey::vnkey_log, Error)
