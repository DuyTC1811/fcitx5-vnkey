#pragma once
#include <memory>
#include <string>
#include <string_view>

#include "input_method.h"
#include "keyinput.h"

namespace engine {
    enum class Action {
        PASS_THROUGH, // core khong xu ly, tra phim lai cho app
        UPDATE_PREEDIT, // cap nhat preedit = text
        COMMIT // commit text, xoa buffer
    };

    struct Result {
        Action action = Action::PASS_THROUGH;
        std::string text; // UTF-8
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

        [[nodiscard]] bool empty() const {
            return raw_.empty();
        }

        // Nap lai mot tu da co trong app de go tiep ("viê" + "tj" -> "việt").
        // false (va buffer rong) neu bo go khong tao lai dung chu do.
        bool restore(std::u32string_view word);

        [[nodiscard]] std::string preedit() const;

    private:
        [[nodiscard]] Result show() const;
        [[nodiscard]] std::string finishedWord() const;
        void feedChar(char32_t orig);
        std::unique_ptr<InputMethodDef> method_;
        Config cfg_;
        std::u32string raw_; // phim tho nguoi dung da go: "mas"
        std::u32string flat_; // raw da GOP cac cap huy (ff->f, aaa->aa) — hien khi literal
        Syllable syl_; // trang thai am tiet: vowel="a", tone=1
        bool literal_ = false; // spellcheck vo: hien raw, ngung transform
        bool delayedMark_ = false; // dau chu duoc go SAU khi da co coda (data, depe)
    };

    std::string toUtf8(std::u32string_view s);

    // Giai ma UTF-8; byte sai duoc thay bang U+FFFD.
    std::u32string fromUtf8(std::string_view s);
} // namespace engine
