// addon/utils/log.h
// Log chung cho mọi file của addon, dùng hệ thống log của Fcitx5 (category "telexkey").
// Bật log debug: make log (hoặc fcitx5 -r --verbose=telexkey=5).
//
// Quy ước dòng log (tiếng Việt, viết hoa):
//   [NHÃN] ...                      Sự kiện chính: [PHÍM] [ĐẶT-LẠI] [KÍCH-HOẠT] [KHỞI-ĐỘNG].
//      ↳ BƯỚC     TÊN = GIÁ-TRỊ  TÊN = ...   Những gì xảy ra với sự kiện trên (NẠP-LẠI, XỬ-LÝ, SỬA);
//                                   tên bước căn đủ 8 ký tự cho các cột thẳng hàng.
//   - TÊN, GIÁ-TRỊ cố định viết hoa, nối bằng gạch ngang, không dấu cách: CÁCH = BACKSPACE-GIẢ.
//   - Dấu = có dấu cách hai bên; các trường cách nhau hai dấu cách.
//   - Dữ liệu động (tên phím, frontend, chữ người dùng gõ) giữ nguyên; chữ gõ để trong ngoặc kép.
//   - Xem đẹp (bỏ tiền tố Fcitx5, tô màu): make log, hoặc addon/utils/telexkey-log.sh < file.log.
//
// Ví dụ:
//   TELEXKEY_DEBUG() << "   ↳ SỬA      XOÁ = " << n << "  CHÈN = \"" << text << "\"";
//
// Core không dùng file này: core thuần C++, không phụ thuộc Fcitx5.
// Chữ người dùng gõ chỉ được ghi ở mức Debug (mặc định tắt), không ghi ở Info trở lên.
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

    /// Mô tả surrounding text của input context cho log.
    ///
    /// Gồm: app có hỗ trợ không, con trỏ ở đâu, và một đoạn chữ ngay trước con trỏ
    /// (để đối chiếu với chữ bộ gõ nghĩ là đang hiện).
    /// Ví dụ: app có "xin chào viê|" -> "CON-TRỎ = 12  NEO = 12  ĐỘ-DÀI = 12  TRƯỚC-CON-TRỎ = \"xin chào viê\"".
    ///
    /// @param ic  Input context cần mô tả.
    /// @return Chuỗi mô tả cho log.
    std::string describeSurrounding(const fcitx::InputContext* ic);

    /// Mô tả toàn bộ input context cho log.
    ///
    /// Gồm: chương trình, frontend (ibus/dbus/wayland/xim...), đường app nối với Fcitx5
    /// (client_route.h), display, focus, preedit, vị trí con trỏ, bàn phím ảo, mọi capability flag,
    /// surrounding.
    /// Ví dụ: Firefox qua GTK3 -> "  CHƯƠNG-TRÌNH = firefox  FRONTEND = dbus  ĐƯỜNG = GTK3  ...".
    ///
    /// @param ic  Input context cần mô tả.
    /// @return Chuỗi mô tả cho log.
    std::string describeInputContext(const fcitx::InputContext* ic);

    /// Đổi giá trị đúng/sai thành chữ cho log.
    ///
    /// Ví dụ: true -> "CÓ", false -> "KHÔNG".
    ///
    /// @param value  Giá trị cần đổi.
    /// @return "CÓ" hoặc "KHÔNG".
    const char* yesNo(bool value);

    /// Tên dễ đọc của sự kiện reset, dùng trong log.
    ///
    /// Ví dụ: InputContextFocusOut -> "MẤT-FOCUS"; InputContextReset -> "APP-RESET";
    /// loại không biết -> số của loại đó.
    ///
    /// @param type  Loại sự kiện.
    /// @return Tên sự kiện.
    std::string eventName(fcitx::EventType type);

    /// Tên dễ đọc của Action thay vì số, dùng trong log.
    ///
    /// Ví dụ: PASS_THROUGH -> "BỎ-QUA", UPDATE_PREEDIT -> "CẬP-NHẬT", COMMIT -> "CHỐT".
    ///
    /// @param action  Hành động core trả về.
    /// @return Tên hành động.
    const char* actionName(engine::Action action);
} // namespace telexkey

#define TELEXKEY_DEBUG() FCITX_LOGC(::telexkey::telexkey_log, Debug)
#define TELEXKEY_INFO()  FCITX_LOGC(::telexkey::telexkey_log, Info)
#define TELEXKEY_WARN()  FCITX_LOGC(::telexkey::telexkey_log, Warn)
