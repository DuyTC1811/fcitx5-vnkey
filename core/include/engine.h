#pragma once
#include <memory>
#include <string>
#include <string_view>

#include "input_method.h"
#include "keyinput.h"

namespace engine {
    /// Việc addon cần làm sau một phím.
    enum class Action {
        PASS_THROUGH,   // Core không xử lý, trả phím lại cho app. Ví dụ: Enter khi chưa gõ gì.
        UPDATE_PREEDIT, // Cập nhật chữ đang gõ thành `text`. Ví dụ: "vie" + "e" -> "viê".
        COMMIT          // Chốt `text` vào app và xoá bộ đệm. Ví dụ: "vieetj" + Space -> "việt ".
    };

    /// Kết quả xử lý một phím.
    ///
    /// Ví dụ: gõ "mas" rồi Enter -> {COMMIT, "má", forwardKey = true}: chốt "má", app vẫn nhận Enter.
    struct Result {
        Action action = Action::PASS_THROUGH;
        /// Chữ cần hiện hoặc cần chốt, mã hoá UTF-8.
        std::string text;
        /// Chốt xong vẫn trả phím gốc cho app (Enter gửi tin nhắn, Tab nhảy ô).
        bool forwardKey = false;
    };

    /// Tuỳ chọn của bộ gõ.
    struct Config {
        /// true: đặt thanh kiểu mới ("hoá"); false: kiểu cũ ("hóa").
        bool newToneStyle = true;
        /// Chỉ biến đổi khi âm tiết còn có thể là tiếng Việt. Ví dụ: "user" chốt lại đúng "user", không thành "ủe".
        bool spellCheck = true;
    };

    /// Bộ xử lý phím: nhận từng phím, trả về việc addon cần làm. Đây là API duy nhất addon được dùng.
    ///
    /// Ví dụ: process('v'), process('i'), process('e'), process('e') -> UPDATE_PREEDIT "viê";
    /// process(Space) -> COMMIT "viê ".
    class InputProcessor {
    public:
        /// Tạo bộ xử lý theo một kiểu gõ.
        ///
        /// Ví dụ: InputProcessor p(makeTelex(), Config{.newToneStyle = false});
        ///
        /// @param method  Luật kiểu gõ, ví dụ makeTelex().
        /// @param cfg     Tuỳ chọn bộ gõ.
        explicit InputProcessor(std::unique_ptr<InputMethodDef> method, Config cfg = {});

        ~InputProcessor();

        /// Xử lý một phím.
        ///
        /// Ví dụ: đang gõ "viet", phím 'j' -> {UPDATE_PREEDIT, "việt"};
        /// đang gõ "user", phím Space -> {COMMIT, "user "} (không phải tiếng Việt nên trả lại đúng phím đã gõ).
        ///
        /// @param key  Phím người dùng nhấn.
        /// @return Việc addon cần làm.
        Result process(KeyInput key);

        /// Quên từ đang gõ, bắt đầu từ mới.
        ///
        /// Ví dụ: đang gõ "viê", người dùng click chỗ khác -> reset(), phím sau bắt đầu từ mới.
        void reset();

        /// Chưa gõ phím nào của từ hiện tại.
        ///
        /// Ví dụ: vừa tạo hoặc vừa chốt từ -> true; đã gõ "v" -> false.
        ///
        /// @return true nếu bộ đệm rỗng.
        [[nodiscard]] bool empty() const {
            return raw_.empty();
        }

        /// Nạp lại một từ đã có trong app để gõ tiếp.
        ///
        /// Ví dụ: app đang có "viê", restore(U"viê") rồi gõ "tj" -> "việt".
        ///
        /// @param word  Từ ngay trước con trỏ trong app.
        /// @return true nếu tạo lại đúng từ đó; false (và bộ đệm rỗng) nếu không.
        bool restore(std::u32string_view word);

        /// Chữ đang gõ, như người dùng thấy trên màn hình.
        ///
        /// Ví dụ: đã gõ "vieetj" -> "việt"; đã gõ "kafk" (không phải tiếng Việt) -> "kafk".
        ///
        /// @return Chữ đang gõ, mã hoá UTF-8.
        [[nodiscard]] std::string preedit() const;

    private:
        /// Kết quả UPDATE_PREEDIT với chữ đang gõ.
        [[nodiscard]] Result show() const;

        /// Chữ chốt khi hết từ (Space, dấu câu, Enter, Tab).
        ///
        /// Từ không phải tiếng Việt thì trả lại các phím đã gõ.
        /// Ví dụ: "vieetj" -> "việt"; "user" (đang hiện "ủe") -> "user"; "showw" (đang hiện "show") -> "show".
        ///
        /// @return Chữ cần chốt, mã hoá UTF-8.
        [[nodiscard]] std::string finishedWord() const;

        /// Đưa một phím chữ cái vào âm tiết: biến đổi (thanh, dấu chữ) hoặc nối thêm.
        ///
        /// Ví dụ: âm tiết "viet" + 'j' -> "việt"; "vi" + 'e' -> "vie".
        ///
        /// @param orig  Phím gốc, giữ nguyên chữ hoa/thường.
        void feedChar(char32_t orig);

        std::unique_ptr<InputMethodDef> method_;
        Config cfg_;
        /// Mọi phím đã gõ, đúng thứ tự. Ví dụ: "mass". Dùng cho Esc và khi nạp lại từ.
        std::u32string raw_;
        /// raw_ đã gộp các cặp huỷ (ff -> f, aaa -> aa). Hiện ra khi từ không phải tiếng Việt.
        /// Ví dụ: gõ "mass" -> "mas".
        std::u32string flat_;
        /// raw_ bỏ phím huỷ dấu chữ nhưng giữ cặp huỷ thanh. Chốt khi phụ âm đầu không phải tiếng Việt.
        /// Ví dụ: "showw" -> "show"; "class" -> "class" (giữ "ss").
        std::u32string foreign_;
        /// Âm tiết đang gõ. Ví dụ: gõ "as" -> vowel "a", tone 1.
        Syllable syl_;
        /// Kiểm tra chính tả thấy không phải tiếng Việt: hiện flat_, ngừng biến đổi. Ví dụ: "kafk".
        bool literal_ = false;
        /// Dấu chữ gõ sau phụ âm cuối. Ví dụ: "dat" + "a" -> "dât", "dep" + "e" -> "dêp".
        bool delayedMark_ = false;
    };

    /// Mã hoá chuỗi Unicode sang UTF-8.
    ///
    /// Ví dụ: U"việt" -> "vi\xe1\xbb\x87t" (4 ký tự, 6 byte).
    ///
    /// @param s  Chuỗi Unicode.
    /// @return Chuỗi UTF-8.
    std::string toUtf8(std::u32string_view s);

    /// Giải mã UTF-8 sang chuỗi Unicode. Byte sai được thay bằng U+FFFD.
    ///
    /// Ví dụ: "việt" -> U"việt"; "a\xff" -> U"a\uFFFD".
    ///
    /// @param s  Chuỗi UTF-8.
    /// @return Chuỗi Unicode.
    std::u32string fromUtf8(std::string_view s);
} // namespace engine
