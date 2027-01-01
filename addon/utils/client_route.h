// addon/utils/client_route.h
// Duong app noi voi Fcitx5, doan tu frontend va bo co ma app gui len. Fcitx5 khong gui ten
// toolkit; cach doan dua tren ma nguon fcitx5-gtk 5.1.3:
//   - module GTK3 dat KeyEventOrderFix + ReportKeyRepeat, dua phim gia vao hang doi GDK
//     (gdk_event_put) nhung ap dung chu commit NGAY
//   - module GTK4 chi dat ReportKeyRepeat va BO QUA phim gia (_fcitx_im_context_forward_key_cb rong)
// Doi phien ban fcitx5-gtk/qt thi cach doan co the sai: xem dong [KÍCH-HOẠT] trong log.
#pragma once

#include <string_view>

#include <fcitx/inputcontext.h>

namespace telexkey {
    enum class ClientRoute {
        GNOME_SHELL, // frontend ibus, ten app rong: moi app qua gnome-shell dung chung mot IC
        IBUS,        // frontend ibus co ten app (ibus-daemon khac gnome-shell)
        GTK3_MODULE, // frontend dbus + KeyEventOrderFix
        GTK4_MODULE, // frontend dbus + ReportKeyRepeat, khong co KeyEventOrderFix (co the la Qt)
        XIM,         // app X11 qua XIM
        WAYLAND_IM,  // input-method-v2 (KWin, wlroots...)
        OTHER,
    };

    inline ClientRoute detectClientRoute(const fcitx::InputContext* ic) {
        const std::string_view frontend = ic->frontendName();
        const auto caps = ic->capabilityFlags();
        if (frontend == "ibus") {
            const bool viaGnomeShell = ic->program().empty() || ic->program() == "gnome-shell";
            return viaGnomeShell ? ClientRoute::GNOME_SHELL : ClientRoute::IBUS;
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
