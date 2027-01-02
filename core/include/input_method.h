#pragma once
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "syllable.h"

namespace engine {
    /// Việc một phím làm với âm tiết đang gõ.
    ///
    /// Ví dụ (Telex): "a" + s -> {TONE, 1} thành "á"; "â" + a -> {CANCEL_MARK, MARK_CIRCUMFLEX} thành "aa".
    struct Transform {
        /// TONE: đặt thanh; MARK: đặt dấu chữ; CANCEL_*: gõ lặp để huỷ; NONE: phím thường.
        enum class Kind { TONE, MARK, CANCEL_TONE, CANCEL_MARK, NONE };
        Kind kind = Kind::NONE;
        /// Với TONE/CANCEL_TONE: số thanh (1-5, xem Syllable::tone). Với MARK/CANCEL_MARK: một hằng MARK_*.
        int value = 0;
    };

    inline constexpr int MARK_CIRCUMFLEX = 1; // Dấu mũ: â ê ô (aa, ee, oo).
    inline constexpr int MARK_HORN = 2;       // Dấu móc/trăng: ă ơ ư (aw, ow, uw).
    inline constexpr int MARK_DSTROKE = 3;    // Gạch ngang: đ (dd).

    /// Luật của một kiểu gõ (Telex...): phím nào biến đổi âm tiết thế nào.
    ///
    /// Ví dụ: Telex coi "s" là thanh sắc, "w" là dấu móc; kiểu gõ khác có thể dùng phím khác.
    class InputMethodDef {
    public:
        virtual ~InputMethodDef() = default;

        /// Xem phím `key` biến đổi âm tiết đang gõ thế nào.
        ///
        /// Ví dụ (Telex): âm tiết "viet" + 'j' -> {TONE, 5}; "vie" + 'e' -> {MARK, MARK_CIRCUMFLEX}.
        ///
        /// @param current  Âm tiết đang gõ.
        /// @param key      Phím vừa nhấn, đã đổi sang chữ thường.
        /// @return Biến đổi cần làm; nullopt nếu là phím thường, chỉ nối thêm vào âm tiết.
        [[nodiscard]] virtual std::optional<Transform> match(const Syllable& current, char32_t key) const = 0;

        /// Tìm chuỗi phím gõ ra một từ, để nạp lại từ đã có sẵn trong app rồi gõ tiếp.
        ///
        /// Ví dụ (Telex): "Việt" -> "Vieetj", "đường" -> "dduwowngf".
        ///
        /// @param word  Từ cần gõ lại.
        /// @return Chuỗi phím theo kiểu gõ này.
        [[nodiscard]] virtual std::u32string keysFor(std::u32string_view word) const = 0;
    };

    /// Tạo luật kiểu gõ Telex.
    ///
    /// Ví dụ: InputProcessor p(makeTelex()); gõ "vieetj" ra "việt".
    ///
    /// @return Đối tượng InputMethodDef cho Telex.
    std::unique_ptr<InputMethodDef> makeTelex();
} // namespace engine
