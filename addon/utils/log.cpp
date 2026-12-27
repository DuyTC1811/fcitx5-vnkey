// addon/utils/log.cpp
#include "utils/log.h"

#include <algorithm>

#include <fcitx/inputcontext.h>
#include <fcitx/surroundingtext.h>

#include "engine.h"

namespace vnkey {
    FCITX_DEFINE_LOG_CATEGORY(vnkey_log, "vnkey");

    std::string describeSurrounding(fcitx::InputContext* ic) {
        constexpr size_t kContext = 20; // so ky tu truoc con tro dua vao log

        if (!ic->capabilityFlags().test(fcitx::CapabilityFlag::SurroundingText)) {
            return "surrounding=khong-ho-tro";
        }
        const fcitx::SurroundingText& st = ic->surroundingText();
        if (!st.isValid()) {
            return "surrounding=khong-hop-le";
        }
        const std::u32string text = engine::fromUtf8(st.text());
        const size_t cursor = std::min<size_t>(st.cursor(), text.size());
        const size_t from = cursor > kContext ? cursor - kContext : 0;
        return "surrounding cursor=" + std::to_string(st.cursor()) + " anchor=" + std::to_string(st.anchor()) +
               " len=" + std::to_string(text.size()) + " truoc-con-tro=\"" +
               engine::toUtf8(std::u32string_view(text).substr(from, cursor - from)) + "\"";
    }

    std::string describeInputContext(const fcitx::InputContext* ic) {
        const auto caps = ic->capabilityFlags();
        const std::string& program = ic->program();
        return "program=" + (program.empty() ? std::string("(KHÔNG RÕ)") : program) +
               " frontend=" + std::string(ic->frontendName()) +
               " surrounding=" + (caps.test(fcitx::CapabilityFlag::SurroundingText) ? "CÓ" : "KHÔNG") +
               " password=" + (caps.test(fcitx::CapabilityFlag::Password) ? "CÓ" : "KHÔNG");
    }

    const char* actionName(const engine::Action action) {
        switch (action) {
            case engine::Action::PASS_THROUGH:
                return "PASS_THROUGH";
            case engine::Action::UPDATE_PREEDIT:
                return "UPDATE";
            case engine::Action::COMMIT:
                return "COMMIT";
        }
        return "?";
    }
} // namespace vnkey
