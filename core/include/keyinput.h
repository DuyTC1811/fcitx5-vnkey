#pragma once
namespace engine {
    /// Một phím người dùng nhấn, ở dạng riêng của core (không dùng fcitx::Key).
    ///
    /// addon/keymap.cpp đổi fcitx::Key sang KeyInput, nhờ vậy core không phụ thuộc Fcitx5.
    /// Ví dụ: phím "a" -> {ch = U'a'}; phím Enter -> {special = ENTER}; Ctrl+S -> {ch = U's', ctrlOrAlt = true}.
    struct KeyInput {
        /// Các phím điều khiển mà bộ gõ cần biết.
        enum class Special { NONE, BACKSPACE, ESCAPE, SPACE, ENTER, DELETE, TAB };

        /// Ký tự Unicode của phím; 0 nếu là phím điều khiển (Enter, mũi tên...).
        char32_t ch = 0;
        /// Phím điều khiển; NONE nếu là phím ký tự.
        Special special = Special::NONE;
        /// Có giữ Ctrl hoặc Alt. Thường là phím tắt, bộ gõ trả lại cho app.
        bool ctrlOrAlt = false;
    };
} // namespace engine
