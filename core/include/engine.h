#pragma once
#include <string>

#include "input_method.h"
#include "keyinput.h"

namespace engine {
    enum class Action {
        PASS_THROUGH, // core khong xu ly, tra phim lai cho app
        UPDATE_PREEDIT, // cap nhat preedit = text
        COMMIT, // commit text, xoa buffer
        COMMIT_WITH_BACKSPACE // gui `backspaces` phim xoa roi commit text (fake-backspace)
    };

    struct Result {
        Action action = Action::PASS_THROUGH;
        std::string text; // UTF-8
        int backspaces = 0;
        bool forwardKey = false; // commit xong VAN tra phim goc cho app (Enter/Tab)
    };

    struct Config {
        bool newToneStyle = true; // "hoá" (true) vs "hóa" (false)
        bool spellCheck = true; // chi bien doi khi am tiet hop le
    };

    // API DUY NHAT ma addon duoc phep dung.
    class InputProcessor {
    public:
        explicit InputProcessor(std::unique_ptr<InputMethodDef> method, Config cfg = {});

        ~InputProcessor();

        Result process(KeyInput key);

        void reset();

        // BUFFER HIỆN TẠI DƯỚI DẠNG UTF8
        [[nodiscard]] std::string preedit() const;

    private:
        [[nodiscard]] Result show() const; // helper: compose + tra UPDATE_PREEDIT
        void feedChar(char32_t orig); // xu ly 1 phim ky tu: transform hoac append
        std::unique_ptr<InputMethodDef> method_;
        Config cfg_;
        std::u32string raw_; // phim tho nguoi dung da go: "mas"
        std::u32string flat_; // raw da GOP cac cap huy (ff->f, aaa->aa) — hien khi literal
        Syllable syl_; // trang thai am tiet: vowel="a", tone=1
        bool literal_ = false; // spellcheck vo: hien raw, ngung transform
        bool delayedMark_ = false; // dau chu duoc go SAU khi da co coda (data, depe)
    };

    // Tien ich chuyen doi (implement trong engine.cpp)
    std::string toUtf8(std::u32string_view s);
} // namespace engine
