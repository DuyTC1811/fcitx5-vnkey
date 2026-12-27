// addon/utils/log.cpp
#include "utils/log.h"

#include <algorithm>

#include <fcitx/event.h>
#include <fcitx/inputcontext.h>
#include <fcitx/surroundingtext.h>

#include "engine.h"

namespace vnkey {
    FCITX_DEFINE_LOG_CATEGORY(vnkey_log, "vnkey");

    std::string describeSurrounding(fcitx::InputContext* ic) {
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
               engine::toUtf8(std::u32string_view(text).substr(from, cursor - from)) + "\"";
    }

    std::string describeInputContext(const fcitx::InputContext* ic) {
        const auto caps = ic->capabilityFlags();
        const std::string& program = ic->program();
        return "CHƯƠNG-TRÌNH = " + (program.empty() ? std::string("KHÔNG-RÕ") : program) +
               "  FRONTEND = " + std::string(ic->frontendName()) +
               "  SURROUNDING = " + yesNo(caps.test(fcitx::CapabilityFlag::SurroundingText)) +
               "  MẬT-KHẨU = " + yesNo(caps.test(fcitx::CapabilityFlag::Password));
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
} // namespace vnkey
