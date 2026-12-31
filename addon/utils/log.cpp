// addon/utils/log.cpp
#include "utils/log.h"

#include <algorithm>
#include <iomanip>
#include <sstream>

#include <fcitx/event.h>
#include <fcitx/inputcontext.h>
#include <fcitx/surroundingtext.h>

#include "engine.h"
#include "utils/client_route.h"

namespace telexkey {
    FCITX_DEFINE_LOG_CATEGORY(telexkey_log, "telexkey");

    namespace {
        // Xuong dong / tab trong chu cua app viet thanh "\n" / "\t" de moi dong log van tron mot dong.
        std::string escapeControlChars(const std::string& text) {
            std::string out;
            out.reserve(text.size());
            for (const char c : text) {
                switch (c) {
                    case '\n':
                        out += "\\n";
                        break;
                    case '\t':
                        out += "\\t";
                        break;
                    default:
                        out += c;
                }
            }
            return out;
        }
    } // namespace

    std::string describeSurrounding(const fcitx::InputContext* ic) {
        constexpr size_t kContext = 20; // so ky tu truoc con tro dua vao log

        if (!ic->capabilityFlags().test(fcitx::CapabilityFlag::SurroundingText)) {
            return "SURROUNDING = KHÔNG-HỖ-TRỢ";
        }
        const fcitx::SurroundingText& st = ic->surroundingText();
        if (!st.isValid()) {
            return "SURROUNDING = KHÔNG-HỢP-LỆ";
        }
        const std::u32string text = engine::fromUtf8(st.text());
        const size_t cursor = std::min<size_t>(st.cursor(), text.size());
        const size_t from = cursor > kContext ? cursor - kContext : 0;
        return "CON-TRỎ = " + std::to_string(st.cursor()) + "  NEO = " + std::to_string(st.anchor()) +
               "  ĐỘ-DÀI = " + std::to_string(text.size()) + "  TRƯỚC-CON-TRỎ = \"" +
               escapeControlChars(engine::toUtf8(std::u32string_view(text).substr(from, cursor - from))) + "\"";
    }

    namespace {
        struct NamedFlag {
            fcitx::CapabilityFlag flag;
            const char* name;
        };

        // Ten cac co dung nhu trong fcitx-utils/capabilityflags.h, de doi chieu voi tai lieu Fcitx5.
        constexpr NamedFlag kCapabilityNames[] = {
            {.flag = fcitx::CapabilityFlag::ClientSideUI, .name = "ClientSideUI"},
            {.flag = fcitx::CapabilityFlag::Preedit, .name = "Preedit"},
            {.flag = fcitx::CapabilityFlag::ClientSideControlState, .name = "ClientSideControlState"},
            {.flag = fcitx::CapabilityFlag::Password, .name = "Password"},
            {.flag = fcitx::CapabilityFlag::FormattedPreedit, .name = "FormattedPreedit"},
            {.flag = fcitx::CapabilityFlag::ClientUnfocusCommit, .name = "ClientUnfocusCommit"},
            {.flag = fcitx::CapabilityFlag::SurroundingText, .name = "SurroundingText"},
            {.flag = fcitx::CapabilityFlag::Email, .name = "Email"},
            {.flag = fcitx::CapabilityFlag::Digit, .name = "Digit"},
            {.flag = fcitx::CapabilityFlag::Uppercase, .name = "Uppercase"},
            {.flag = fcitx::CapabilityFlag::Lowercase, .name = "Lowercase"},
            {.flag = fcitx::CapabilityFlag::NoAutoUpperCase, .name = "NoAutoUpperCase"},
            {.flag = fcitx::CapabilityFlag::Url, .name = "Url"},
            {.flag = fcitx::CapabilityFlag::Dialable, .name = "Dialable"},
            {.flag = fcitx::CapabilityFlag::Number, .name = "Number"},
            {.flag = fcitx::CapabilityFlag::NoOnScreenKeyboard, .name = "NoOnScreenKeyboard"},
            {.flag = fcitx::CapabilityFlag::SpellCheck, .name = "SpellCheck"},
            {.flag = fcitx::CapabilityFlag::NoSpellCheck, .name = "NoSpellCheck"},
            {.flag = fcitx::CapabilityFlag::WordCompletion, .name = "WordCompletion"},
            {.flag = fcitx::CapabilityFlag::UppercaseWords, .name = "UppercaseWords"},
            {.flag = fcitx::CapabilityFlag::UppwercaseSentences, .name = "UppercaseSentences"},
            {.flag = fcitx::CapabilityFlag::Alpha, .name = "Alpha"},
            {.flag = fcitx::CapabilityFlag::Name, .name = "Name"},
            {.flag = fcitx::CapabilityFlag::GetIMInfoOnFocus, .name = "GetIMInfoOnFocus"},
            {.flag = fcitx::CapabilityFlag::RelativeRect, .name = "RelativeRect"},
            {.flag = fcitx::CapabilityFlag::Terminal, .name = "Terminal"},
            {.flag = fcitx::CapabilityFlag::Date, .name = "Date"},
            {.flag = fcitx::CapabilityFlag::Time, .name = "Time"},
            {.flag = fcitx::CapabilityFlag::Multiline, .name = "Multiline"},
            {.flag = fcitx::CapabilityFlag::Sensitive, .name = "Sensitive"},
            {.flag = fcitx::CapabilityFlag::KeyEventOrderFix, .name = "KeyEventOrderFix"},
            {.flag = fcitx::CapabilityFlag::ReportKeyRepeat, .name = "ReportKeyRepeat"},
            {.flag = fcitx::CapabilityFlag::ClientSideInputPanel, .name = "ClientSideInputPanel"},
            {.flag = fcitx::CapabilityFlag::Disable, .name = "Disable"},
            {.flag = fcitx::CapabilityFlag::CommitStringWithCursor, .name = "CommitStringWithCursor"},
        };

        // Vi du: "0x6001000032 [Preedit|FormattedPreedit|ClientUnfocusCommit|...]"
        std::string describeCapabilities(const fcitx::CapabilityFlags caps) {
            std::ostringstream out;
            out << "0x" << std::hex << caps << " [";
            auto separator = "";
            for (const auto& [flag, name] : kCapabilityNames) {
                if (caps.test(flag)) {
                    out << separator << name;
                    separator = "|";
                }
            }
            out << "]";
            return out.str();
        }

        // Vi du: "(120,340 1x22)" = (trai,tren rong x cao)
        std::string describeRect(const fcitx::Rect& rect) {
            return "(" + std::to_string(rect.left()) + "," + std::to_string(rect.top()) + " " +
                   std::to_string(rect.width()) + "x" + std::to_string(rect.height()) + ")";
        }
    } // namespace

    std::string describeInputContext(const fcitx::InputContext* ic) {
        const std::string& program = ic->program();
        const std::string display = ic->display();
        return "  CHƯƠNG-TRÌNH = " + (program.empty() ? std::string("KHÔNG-RÕ") : program) +
               "  FRONTEND = " + std::string(ic->frontendName()) +
               "  ĐƯỜNG = " + clientRouteName(detectClientRoute(ic)) +
               "  DISPLAY = " + (display.empty() ? std::string("KHÔNG-RÕ") : display) +
               "  FOCUS = " + yesNo(ic->hasFocus()) +
               "  PREEDIT-BẬT = " + yesNo(ic->isPreeditEnabled()) +
               "  CON-TRỎ-Ô = " + describeRect(ic->cursorRect()) +
               "  BÀN-PHÍM-ẢO = " + yesNo(ic->isVirtualKeyboardVisible()) +
               "  CAPS = " + describeCapabilities(ic->capabilityFlags()) +
               "  " + describeSurrounding(ic);
    }

    const char* yesNo(const bool value) {
        return value ? "CÓ" : "KHÔNG";
    }

    std::string eventName(const fcitx::EventType type) {
        switch (type) {
            case fcitx::EventType::InputContextFocusOut:
                return "MẤT-FOCUS";
            case fcitx::EventType::InputContextReset:
                return "APP-RESET";
            case fcitx::EventType::InputContextSwitchInputMethod:
                return "ĐỔI-BỘ-GÕ";
            case fcitx::EventType::InputContextInputMethodDeactivated:
                return "TẮT-BỘ-GÕ";
            default:
                return std::to_string(static_cast<unsigned>(type));
        }
    }

    const char* actionName(const engine::Action action) {
        switch (action) {
            case engine::Action::PASS_THROUGH:
                return "BỎ-QUA";
            case engine::Action::UPDATE_PREEDIT:
                return "CẬP-NHẬT";
            case engine::Action::COMMIT:
                return "CHỐT";
        }
        return "?";
    }
} // namespace telexkey
