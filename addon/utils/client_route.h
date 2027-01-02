// addon/utils/client_route.h
// Đường app nối với Fcitx5, đoán từ frontend và bộ cờ mà app gửi lên. Fcitx5 không gửi tên
// toolkit; cách đoán dựa trên mã nguồn fcitx5-gtk 5.1.3:
//   - Module GTK3 đặt KeyEventOrderFix + ReportKeyRepeat, đưa phím giả vào hàng đợi GDK
//     (gdk_event_put) nhưng áp dụng chữ commit ngay.
//   - Module GTK4 chỉ đặt ReportKeyRepeat và bỏ qua phím giả (_fcitx_im_context_forward_key_cb rỗng).
// Đổi phiên bản fcitx5-gtk/qt thì cách đoán có thể sai: xem dòng [KÍCH-HOẠT] trong log.
#pragma once

#include <string_view>

#include <fcitx/inputcontext.h>

namespace telexkey {
    /// Đường app nối với Fcitx5.
    enum class ClientRoute {
        GNOME_SHELL, // Frontend ibus, tên app rỗng: mọi app qua gnome-shell dùng chung một IC.
        IBUS,        // Frontend ibus có tên app (ibus-daemon khác gnome-shell).
        GTK3_MODULE, // Frontend dbus + KeyEventOrderFix.
        GTK4_MODULE, // Frontend dbus + ReportKeyRepeat, không có KeyEventOrderFix (có thể là Qt).
        XIM,         // App X11 qua XIM.
        WAYLAND_IM,  // input-method-v2 (KWin, wlroots...).
        OTHER,       // Không đoán được.
    };

    /// Đoán đường app nối với Fcitx5.
    ///
    /// Ví dụ: frontend "ibus", tên app rỗng -> GNOME_SHELL; frontend "dbus" có KeyEventOrderFix -> GTK3_MODULE.
    ///
    /// @param ic  Input context của app.
    /// @return Đường nối đoán được; OTHER nếu không đoán được.
    inline ClientRoute detectClientRoute(const fcitx::InputContext* ic) {
        const std::string_view frontend = ic->frontendName();
        const auto caps = ic->capabilityFlags();
        if (frontend == "ibus") {
            return ic->program().empty() ? ClientRoute::GNOME_SHELL : ClientRoute::IBUS;
        }
        if (frontend == "xim") {
            return ClientRoute::XIM;
        }
        if (frontend == "wayland" || frontend == "wayland_v2") {
            return ClientRoute::WAYLAND_IM;
        }
        if (frontend == "dbus") {
            if (caps.test(fcitx::CapabilityFlag::KeyEventOrderFix)) {
                return ClientRoute::GTK3_MODULE;
            }
            if (caps.test(fcitx::CapabilityFlag::ReportKeyRepeat)) {
                return ClientRoute::GTK4_MODULE;
            }
        }
        return ClientRoute::OTHER;
    }

    /// Tên dễ đọc của đường nối, dùng trong log.
    ///
    /// Ví dụ: GTK4_MODULE -> "GTK4-HOẶC-QT"; OTHER -> "KHÁC".
    ///
    /// @param route  Đường nối.
    /// @return Tên viết hoa.
    inline const char* clientRouteName(const ClientRoute route) {
        switch (route) {
            case ClientRoute::GNOME_SHELL:
                return "QUA-GNOME-SHELL";
            case ClientRoute::IBUS:
                return "IBUS";
            case ClientRoute::GTK3_MODULE:
                return "GTK3";
            case ClientRoute::GTK4_MODULE:
                return "GTK4-HOẶC-QT";
            case ClientRoute::XIM:
                return "X11-XIM";
            case ClientRoute::WAYLAND_IM:
                return "WAYLAND-IM";
            case ClientRoute::OTHER:
                return "KHÁC";
        }
        return "?";
    }
} // namespace telexkey
