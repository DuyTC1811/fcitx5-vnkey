#pragma once
#include <string>
#include <string_view>

#include "engine.h"
#include "keyinput.h"

namespace engine {
    // MỘT LẦN SỬA VĂN BẢN TRONG APP: xoá `backspaces` ký tự trước con trỏ, rồi chèn `insert`.
    struct Edit {
        int backspaces = 0;
        std::string insert;      // UTF-8
        bool consumeKey = false; // true: bộ gõ nuốt phím gốc; false: app nhận phím gốc

        [[nodiscard]] bool empty() const {
            return backspaces == 0 && insert.empty();
        }

        bool operator==(const Edit&) const = default;
    };

    // Phần khác nhau giữa chữ đang hiện trong app và chữ cần hiện, đếm theo code point.
    // "viet" -> "việt": xoá 2 ("et"), chèn "ệt".
    [[nodiscard]] Edit diffText(std::u32string_view shown, std::u32string_view wanted);

    // GÕ THẲNG (không preedit, không gạch chân).
    // Nhớ chữ của từ đang gõ đã được đưa vào app, và biến mỗi Result của
    // InputProcessor thành một Edit: số ký tự cần xoá + chuỗi cần commit.
    // Không phụ thuộc Fcitx5: addon chỉ việc thực thi Edit.
    //
    // Phím mà app tự xử lý đã ra đúng kết quả (chữ thường, Space, Backspace xoá
    // đúng 1 ký tự) thì TRẢ LẠI cho app thay vì xoá/commit giả: phần lớn phím đi
    // đường tự nhiên, chỉ phím biến đổi (dấu, mũ...) mới cần sửa chữ.
    class DirectOutput {
    public:
        // `key`: phím gốc đã sinh ra `result`.
        [[nodiscard]] Edit apply(const Result& result, const KeyInput& key);

        // Quên từ đang gõ (đổi focus, click chuột...): chữ đã nằm trong app, không xoá nữa.
        void reset();

        // App tu goi reset (Firefox goi sau MOI phim no tu xu ly): quen tu dang go nhung GIU
        // knownTail(), vi chu truoc con tro van dung la chu bo go biet. Phim sau nap lai tu
        // bang resumeWord (kiem tra voi surrounding text) va go tiep: "c|" + "oo" -> "cô".
        void forgetWord();

        // Tu `word` da nam ngay truoc con tro trong app (vua nap lai bang InputProcessor::restore).
        void restore(std::u32string_view word);

        [[nodiscard]] const std::u32string& shown() const {
            return shown_;
        }

        // Doan chu ngay truoc con tro ma bo go BIET CHAC (do chinh no dua vao app): tu dang go,
        // tu vua chot kem dau cach, tru di cac ky tu Backspace da xoa. Rong khi khong biet
        // (Enter, phim mui ten, phim tat...). Dung de kiem tra surrounding text cua app con moi.
        [[nodiscard]] const std::u32string& knownTail() const {
            return tail_;
        }

    private:
        // App tu xu ly phim goc: cap nhat doan chu da biet theo phim do.
        void appHandles(const KeyInput& key);

        std::u32string shown_;
        std::u32string tail_;
    };

    // Tu (chu cai Latin/tieng Viet) nam sat ngay truoc con tro; rong neu khong co hoac qua dai.
    [[nodiscard]] std::u32string_view lastWord(std::u32string_view textBeforeCursor);

    // Nap lai tu ngay truoc con tro de go tiep: "viê|" + "tj" -> "việt".
    // Chi chay khi bo go dang khong go tu nao, VA chu truoc con tro app bao khop voi
    // knownTail(): app gui surrounding text cu (LibreOffice cham vai phim) thi bo qua,
    // khong nap nham tu cu roi xoa mat chu. true neu da nap.
    bool resumeWord(InputProcessor& processor, DirectOutput& output, std::u32string_view textBeforeCursor);
} // namespace engine
