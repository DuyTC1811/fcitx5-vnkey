#pragma once
#include <string>
#include <string_view>

#include "engine.h"
#include "keyinput.h"

namespace engine {
    /// Một lần sửa chữ trong app: xoá `backspaces` ký tự trước con trỏ, rồi chèn `insert`.
    ///
    /// Ví dụ: app đang có "viet", cần thành "việt" -> {backspaces = 2, insert = "ệt"}.
    struct Edit {
        /// Số ký tự cần xoá trước con trỏ, đếm theo code point.
        int backspaces = 0;
        /// Chuỗi cần chèn, mã hoá UTF-8.
        std::string insert;
        /// true: bộ gõ nuốt phím gốc; false: app vẫn nhận phím gốc.
        /// Ví dụ: gõ "j" trong "viet" -> true (app không được thêm "j"); Enter -> false (app vẫn xuống dòng).
        bool consumeKey = false;

        /// Không cần sửa gì.
        ///
        /// Ví dụ: {backspaces = 0, insert = ""} -> true.
        ///
        /// @return true nếu không xoá và không chèn gì.
        [[nodiscard]] bool empty() const {
            return backspaces == 0 && insert.empty();
        }

        bool operator==(const Edit&) const = default;
    };

    /// Tính phần cần sửa để chữ đang hiện trong app thành chữ cần hiện.
    ///
    /// Giữ nguyên phần đầu giống nhau, xoá phần đuôi cũ rồi chèn phần đuôi mới.
    /// Ví dụ: "viet" -> "việt": xoá 2 ký tự ("et"), chèn "ệt".
    ///
    /// @param shown   Chữ đang hiện trong app.
    /// @param wanted  Chữ cần hiện.
    /// @return Số ký tự cần xoá (đếm theo code point, không phải byte) và chuỗi cần chèn.
    [[nodiscard]] Edit diffText(std::u32string_view shown, std::u32string_view wanted);

    /// Gõ thẳng vào app (không preedit, không gạch chân).
    ///
    /// Nhớ chữ của từ đang gõ đã đưa vào app, và biến mỗi Result của InputProcessor thành
    /// một Edit: số ký tự cần xoá và chuỗi cần chèn. Không phụ thuộc Fcitx5: addon chỉ việc
    /// thực thi Edit.
    ///
    /// Phím mà app tự xử lý đã ra đúng kết quả (chữ thường, Space, Backspace xoá đúng một ký tự)
    /// thì trả lại cho app thay vì xoá rồi chèn giả: phần lớn phím đi đường tự nhiên, chỉ phím
    /// biến đổi (thanh, dấu chữ) mới cần sửa chữ.
    /// Ví dụ: gõ "v", "i", "e" -> app tự nhận từng phím; gõ "e" nữa -> xoá "e", chèn "ê".
    class DirectOutput {
    public:
        /// Đổi kết quả của InputProcessor thành việc sửa chữ trong app.
        ///
        /// Ví dụ: app đang có "viet", result {UPDATE_PREEDIT, "việt"}, key 'j'
        /// -> {backspaces = 2, insert = "ệt", consumeKey = true}.
        ///
        /// @param result  Kết quả InputProcessor::process() trả về cho phím `key`.
        /// @param key     Phím gốc đã sinh ra `result`.
        /// @return Việc sửa chữ; rỗng nếu app tự xử lý phím gốc là đủ.
        [[nodiscard]] Edit apply(const Result& result, const KeyInput& key);

        /// Quên từ đang gõ và đoạn chữ đã biết (đổi focus, click chuột...). Chữ đã nằm trong app, không xoá nữa.
        ///
        /// Ví dụ: đang gõ "viê", click sang ô khác -> reset(); phím sau không xoá "viê" ở ô cũ.
        void reset();

        /// Quên từ đang gõ nhưng giữ knownTail(), vì chữ trước con trỏ vẫn đúng là chữ bộ gõ biết.
        ///
        /// Dùng khi app tự gọi reset (Firefox gọi sau mọi phím nó tự xử lý). Phím sau nạp lại
        /// từ bằng resumeWord() (kiểm tra với surrounding text) rồi gõ tiếp.
        /// Ví dụ: app có "c|", Firefox reset, gõ "oo" -> nạp lại "c" -> "cô".
        void forgetWord();

        /// Báo rằng từ `word` đã nằm ngay trước con trỏ trong app (vừa nạp lại bằng InputProcessor::restore).
        ///
        /// Ví dụ: restore(U"viê"), gõ "t" -> app tự nhận; gõ "j" -> apply() xoá "êt", chèn "ệt".
        ///
        /// @param word  Từ ngay trước con trỏ.
        void restore(std::u32string_view word);

        /// Chữ của từ đang gõ đã đưa vào app.
        ///
        /// Ví dụ: đã gõ "vieetj" -> U"việt"; vừa chốt từ -> rỗng.
        ///
        /// @return Chữ đang hiện trong app.
        [[nodiscard]] const std::u32string& shown() const {
            return shown_;
        }

        /// Đoạn chữ ngay trước con trỏ mà bộ gõ biết chắc (do chính nó đưa vào app).
        ///
        /// Gồm từ đang gõ, hoặc từ vừa chốt kèm dấu cách, trừ đi các ký tự Backspace đã xoá.
        /// Rỗng khi không biết (Enter, phím mũi tên, phím tắt...). Dùng để kiểm tra surrounding
        /// text của app còn mới không.
        /// Ví dụ: gõ "vieetj " -> U"việt "; thêm Backspace -> U"việt"; thêm Enter -> rỗng.
        ///
        /// @return Đoạn chữ đã biết, có thể rỗng.
        [[nodiscard]] const std::u32string& knownTail() const {
            return tail_;
        }

    private:
        /// App tự xử lý phím gốc: cập nhật đoạn chữ đã biết theo phím đó.
        ///
        /// Ví dụ: Backspace -> bỏ ký tự cuối của tail_; Enter, mũi tên -> xoá hết tail_.
        ///
        /// @param key  Phím app nhận.
        void appHandles(const KeyInput& key);

        std::u32string shown_; // Xem shown().
        std::u32string tail_;  // Xem knownTail().
    };

    /// Nạp lại từ ngay trước con trỏ để gõ tiếp.
    ///
    /// Chỉ chạy khi bộ gõ đang không gõ từ nào, và chữ trước con trỏ app báo khớp với
    /// knownTail(). App gửi surrounding text cũ (LibreOffice chậm vài phím) thì bỏ qua, để
    /// không nạp nhầm từ cũ rồi xoá mất chữ.
    /// Ví dụ: app có "viê|", gõ "tj" -> nạp lại "viê" rồi thành "việt".
    ///
    /// @param processor         Bộ xử lý phím, phải đang rỗng.
    /// @param output            Trạng thái gõ thẳng, cung cấp knownTail().
    /// @param textBeforeCursor  Chữ trước con trỏ theo surrounding text của app.
    /// @return true nếu đã nạp lại từ.
    bool resumeWord(InputProcessor& processor, DirectOutput& output, std::u32string_view textBeforeCursor);
} // namespace engine
