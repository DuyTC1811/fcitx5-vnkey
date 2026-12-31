// addon/utils/log.h
// Log chung cho moi file cua addon, dung he thong log cua Fcitx5 (category "telexkey").
// Bat log debug:  make log  (hoac fcitx5 -r --verbose=telexkey=5)
//
// Quy uoc log (tieng Viet, viet hoa):
//   [NHÃN] ...                      su kien chinh: [PHÍM] [ĐẶT-LẠI] [KÍCH-HOẠT] [KHỞI-ĐỘNG]
//      ↳ BƯỚC     TÊN = GIÁ-TRỊ  TÊN = ...   nhung gi xay ra voi su kien tren (NẠP-LẠI, XỬ-LÝ, SỬA),
//                                   ten buoc can de 8 ky tu cho cac cot thang hang
//   - TÊN, GIÁ-TRỊ co dinh viet hoa, noi bang gach ngang, khong dau cach: CÁCH = BACKSPACE-GIẢ
//   - dau = co dau cach hai ben; cac truong cach nhau HAI dau cach
//   - Du lieu dong (ten phim, frontend, chu nguoi dung go) giu nguyen; chu go trong ngoac kep
//   - Xem dep (bo tien to Fcitx5, to mau): make log, hoac  addon/utils/telexkey-log.sh < file.log
//
//   TELEXKEY_DEBUG() << "   ↳ SỬA      XOÁ = " << n << "  CHÈN = \"" << text << "\"";
//
// Core khong dung file nay: core thuan C++, khong phu thuoc Fcitx5.
// Chu nguoi dung go chi duoc ghi o muc Debug (mac dinh tat), khong ghi o Info tro len.
#pragma once

#include <cstdint>
#include <string>

#include <fcitx-utils/log.h>

#include "engine.h"

namespace fcitx {
    enum class EventType : uint32_t;
    class InputContext;
} // namespace fcitx

namespace telexkey {
    FCITX_DECLARE_LOG_CATEGORY(telexkey_log);

    // Mo ta surrounding text cua input context cho log: app co ho tro khong, con tro o dau,
    // va mot doan chu ngay truoc con tro (de doi chieu voi chu bo go nghi la dang hien).
    std::string describeSurrounding(const fcitx::InputContext* ic);

    // Mo ta toan bo input context cho log: uuid, chuong trinh, frontend (ibus/dbus/wayland/xim...),
    // duong app noi voi Fcitx5 (client_route.h), display, focus, preedit, vi tri con tro,
    // moi capability flag, surrounding.
    std::string describeInputContext(const fcitx::InputContext* ic);

    // "CÓ" / "KHÔNG" cho gia tri dung/sai trong log.
    const char* yesNo(bool value);

    // Ten de doc cua su kien reset: "MẤT-FOCUS", "APP-RESET"... (khong biet -> so).
    std::string eventName(fcitx::EventType type);

    // Ten de doc cua Action thay vi so.
    const char* actionName(engine::Action action);
} // namespace telexkey

#define TELEXKEY_DEBUG() FCITX_LOGC(::telexkey::telexkey_log, Debug)
#define TELEXKEY_INFO()  FCITX_LOGC(::telexkey::telexkey_log, Info)
#define TELEXKEY_WARN()  FCITX_LOGC(::telexkey::telexkey_log, Warn)
