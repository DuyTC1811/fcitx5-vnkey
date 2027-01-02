#pragma once
#include <string>
#include <utility>
#include <vector>

namespace engine {
    /// Tách thanh điệu khỏi một nguyên âm chữ thường.
    ///
    /// Ví dụ: 'ệ' -> {'ê', 5}, 'á' -> {'a', 1}, 'b' -> {'b', 0}.
    ///
    /// @param lower  Ký tự chữ thường.
    /// @return Nguyên âm không thanh và số thanh (0 nếu không có thanh, xem Syllable::tone).
    [[nodiscard]] std::pair<char32_t, int> splitTone(char32_t lower);

    /// Một âm tiết tiếng Việt đang gõ: [phụ âm đầu][nguyên âm][phụ âm cuối] + thanh điệu.
    ///
    /// initial, vowel, coda luôn là chữ thường. Chữ hoa/thường gốc lưu ở các cờ up* song song,
    /// và chỉ được áp dụng một chỗ duy nhất: cuối compose().
    /// Ví dụ: "Việt" -> initial "v", vowel "iê", coda "t", tone 5, upInitial {true}.
    struct Syllable {
        /// Phụ âm đầu: "t", "tr", "ngh"... Rỗng nếu từ bắt đầu bằng nguyên âm ("anh").
        std::u32string initial;
        /// Nguyên âm, có dấu chữ nhưng không có thanh: "a", "oa", "ươ"...
        std::u32string vowel;
        /// Phụ âm cuối: "n", "ng", "c", "ch"...
        std::u32string coda;
        std::vector<bool> upInitial; // Cờ chữ hoa cho từng ký tự của initial.
        std::vector<bool> upVowel;   // Cờ chữ hoa cho từng ký tự của vowel.
        std::vector<bool> upCoda;    // Cờ chữ hoa cho từng ký tự của coda.
        /// Thanh điệu: 0 = ngang, 1 = sắc, 2 = huyền, 3 = hỏi, 4 = ngã, 5 = nặng.
        int tone = 0;

        /// Thêm một ký tự vào phụ âm đầu, giữ cờ chữ hoa đi cùng.
        ///
        /// Ví dụ: initial "t" + pushInitial('h', false) -> "th".
        ///
        /// @param c      Ký tự chữ thường.
        /// @param upper  Người dùng gõ chữ hoa.
        void pushInitial(char32_t c, bool upper);

        /// Thêm một ký tự vào nguyên âm, giữ cờ chữ hoa đi cùng.
        ///
        /// Ví dụ: vowel "o" + pushVowel('a', false) -> "oa".
        ///
        /// @param c      Ký tự chữ thường.
        /// @param upper  Người dùng gõ chữ hoa.
        void pushVowel(char32_t c, bool upper);

        /// Thêm một ký tự vào phụ âm cuối, giữ cờ chữ hoa đi cùng.
        ///
        /// Ví dụ: coda "n" + pushCoda('g', false) -> "ng".
        ///
        /// @param c      Ký tự chữ thường.
        /// @param upper  Người dùng gõ chữ hoa.
        void pushCoda(char32_t c, bool upper);

        /// Âm tiết đã vỡ cấu trúc: phụ âm cuối chứa nguyên âm, chỉ còn là chuỗi thô.
        ///
        /// Ví dụ: gõ "mane" -> coda "ne" -> true.
        ///
        /// @return true nếu không thể là tiếng Việt nữa.
        [[nodiscard]] bool broken() const;

        /// Đã có nguyên âm chưa: phải có nguyên âm mới đặt được thanh và dấu chữ.
        ///
        /// Ví dụ: "th" -> false, "tha" -> true.
        ///
        /// @return true nếu vowel không rỗng.
        [[nodiscard]] bool valid() const;

        /// Ghép lại thành chữ hoàn chỉnh: đặt thanh đúng chỗ rồi áp chữ hoa.
        ///
        /// Ví dụ: initial "h", vowel "oa", tone 1 -> "hoá" (kiểu mới) hoặc "hóa" (kiểu cũ).
        ///
        /// @param newToneStyle  true: đặt thanh kiểu mới ("hoá"); false: kiểu cũ ("hóa").
        /// @return Chữ đã ghép.
        [[nodiscard]] std::u32string compose(bool newToneStyle) const;

        /// Tìm nguyên âm nhận dấu thanh.
        ///
        /// Ví dụ: "hoa" kiểu mới -> 1 (chữ "a"), "toan" -> 1 (chữ "a"), "người" -> 1 (chữ "ơ" trong "ươi").
        ///
        /// @param newToneStyle  true: kiểu mới ("hoá"); false: kiểu cũ ("hóa").
        /// @return Vị trí trong vowel; -1 nếu chưa có nguyên âm.
        [[nodiscard]] int tonePosition(bool newToneStyle) const;

        /// Cấu trúc còn có thể là tiếng Việt không (phụ âm cuối hợp lệ). Dùng cho kiểm tra chính tả.
        ///
        /// Ví dụ: coda "ng" -> true; coda "k" (gõ "book") -> false.
        ///
        /// @return true nếu coda là rỗng, c, ch, m, n, ng, nh, p hoặc t.
        [[nodiscard]] bool structureOk() const;

        /// Phụ âm cuối tắc (p, t, c, ch) chỉ đi với thanh sắc hoặc nặng.
        ///
        /// Ví dụ: "học" -> true, "hóc" -> true, "hòc" -> false.
        ///
        /// @return true nếu thanh hợp với phụ âm cuối.
        [[nodiscard]] bool toneOk() const;

        /// Phụ âm đầu có trong tiếng Việt không.
        ///
        /// Ví dụ: "th", "ngh" -> true; "cl", "f", "w", "sh" -> false.
        ///
        /// @return true nếu initial là phụ âm đầu tiếng Việt (hoặc rỗng).
        [[nodiscard]] bool initialOk() const;

        /// Đã là một âm tiết tiếng Việt trọn vẹn chưa (phụ âm đầu, vần, phụ âm cuối đều hợp lệ).
        ///
        /// Ví dụ: "việt", "giữa", "quốc" -> true; "ủe" (gõ "user"), "fĩ" (gõ "fix") -> false.
        ///
        /// @return true nếu là âm tiết tiếng Việt.
        [[nodiscard]] bool isVietnamese() const;
    };
} // namespace engine
