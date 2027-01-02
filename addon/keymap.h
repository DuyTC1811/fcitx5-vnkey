// addon/keymap.h
// Đổi fcitx::Key sang engine::KeyInput. Đây là ranh giới duy nhất nơi kiểu phím
// của Fcitx5 được chuyển sang kiểu phím thuần của core.
#pragma once

#include <fcitx-utils/key.h>

#include "keyinput.h"

namespace fcitx {
    /// Đổi phím của Fcitx5 sang phím của core.
    ///
    /// Ví dụ: phím "a" -> {ch = U'a'}; Return hoặc KP_Enter -> {special = ENTER};
    /// Ctrl+S -> {ch = U's', ctrlOrAlt = true}; Super+L -> {ch = U'l', ctrlOrAlt = true}.
    ///
    /// @param key  Phím Fcitx5 gửi tới.
    /// @return Phím ở dạng của core.
    engine::KeyInput toKeyInput(const Key& key);
} // namespace fcitx
