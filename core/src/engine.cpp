#include "engine.h"

#include <memory>
#include <ranges>
#include <string>

#include "chars.h"
#include "input_method.h"

namespace engine {
    std::string toUtf8(std::u32string_view const s) {
        std::string out;
        out.reserve(s.size() * 2);
        for (char32_t const c: s) {
            if (c < 0x80) {
                out += static_cast<char>(c);
            } else if (c < 0x800) {
                out += static_cast<char>(0xC0 | (c >> 6));
                out += static_cast<char>(0x80 | (c & 0x3F));
            } else if (c < 0x10000) {
                out += static_cast<char>(0xE0 | (c >> 12));
                out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
                out += static_cast<char>(0x80 | (c & 0x3F));
            } else {
                out += static_cast<char>(0xF0 | (c >> 18));
                out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
                out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
                out += static_cast<char>(0x80 | (c & 0x3F));
            }
        }
        return out;
    }

    std::u32string fromUtf8(const std::string_view s) {
        constexpr char32_t replacement = 0xFFFD;
        std::u32string out;
        out.reserve(s.size());
        size_t i = 0;
        while (i < s.size()) {
            const auto lead = static_cast<unsigned char>(s[i]);
            size_t len;
            char32_t cp;
            if (lead < 0x80) {
                len = 1;
                cp = lead;
            } else if ((lead & 0xE0) == 0xC0) {
                len = 2;
                cp = lead & 0x1F;
            } else if ((lead & 0xF0) == 0xE0) {
                len = 3;
                cp = lead & 0x0F;
            } else if ((lead & 0xF8) == 0xF0) {
                len = 4;
                cp = lead & 0x07;
            } else {
                out += replacement;
                ++i;
                continue;
            }
            if (i + len > s.size()) {
                out += replacement;
                break;
            }
            bool ok = true;
            for (size_t k = 1; k < len; ++k) {
                const auto next = static_cast<unsigned char>(s[i + k]);
                if ((next & 0xC0) != 0x80) {
                    ok = false;
                    break;
                }
                cp = cp << 6 | (next & 0x3F);
            }
            if (!ok) {
                out += replacement;
                ++i;
                continue;
            }
            out += cp;
            i += len;
        }
        return out;
    }

    namespace {
        char32_t applyCircumflex(const char32_t c) {
            switch (c) {
                case U'a':
                    return U'â';
                case U'e':
                    return U'ê';
                case U'o':
                    return U'ô';
                default:
                    return c;
            }
        }

        char32_t applyHorn(const char32_t c) {
            switch (c) {
                case U'a':
                    return U'ă';
                case U'o':
                    return U'ơ';
                case U'u':
                    return U'ư';
                default:
                    return c;
            }
        }

        char32_t stripMark(const char32_t c) {
            switch (c) {
                case U'â':
                case U'ă':
                    return U'a';
                case U'ê':
                    return U'e';
                case U'ô':
                case U'ơ':
                    return U'o';
                case U'ư':
                    return U'u';
                default:
                    return c;
            }
        }

        // ÁP DỤNG DẤU CHỮ VÀO NGUYÊN ÂM
        void applyMarkToVowel(std::u32string& vowel, const int mark, const std::u32string& initial) {
            if (mark == MARK_HORN && initial != U"qu" && initial != U"q") {
                for (size_t i = 0; i + 1 < vowel.size(); ++i) {
                    // Cap "uo" -> "ươ": horn ca doi (huowng -> hương)
                    if (vowel[i] == U'u' && vowel[i + 1] == U'o') {
                        vowel[i] = U'ư';
                        vowel[i + 1] = U'ơ';
                        return;
                    }
                    // Cap "ua" -> "ưa": horn vao u, KHONG phai a (ruawr -> rửa, muaw -> mưa)
                    // Voi q/qu thi u thuoc phu am dau, a moi nhan horn (quawng -> quăng)
                    if (vowel[i] == U'u' && vowel[i + 1] == U'a') {
                        vowel[i] = U'ư';
                        return;
                    }
                }
            }
            const auto apply = mark == MARK_CIRCUMFLEX ? applyCircumflex : applyHorn;
            for (char32_t& it: std::views::reverse(vowel)) {
                if (const char32_t m = apply(it); m != it) {
                    it = m;
                    break;
                }
            }
        }
    } // namespace

    namespace {
        void eraseLastKey(std::u32string& s, const char32_t low) {
            for (auto it = s.rbegin(); it != s.rend(); ++it) {
                if (toLowerVi(*it) == low) {
                    s.erase(std::next(it).base());
                    return;
                }
            }
        }

        // Telex khong co phim rieng cho "uơ": "thuowr" luon ra "thưở". Nhung "ươ" khong co phu am
        // cuoi thi khong phai van tieng Viet, tu that la "uơ" (thuở, huơ, thuơ).
        Syllable withLoneUo(Syllable syl) {
            if (syl.coda.empty() && syl.vowel == U"ươ") {
                syl.vowel = U"uơ";
            }
            return syl;
        }
    } // namespace

    InputProcessor::InputProcessor(std::unique_ptr<InputMethodDef> method, const Config cfg) :
        method_(std::move(method)), cfg_(cfg) {}

    InputProcessor::~InputProcessor() = default;

    void InputProcessor::reset() {
        raw_.clear();
        flat_.clear();
        syl_ = Syllable{};
        literal_ = false;
        delayedMark_ = false;
    }

    bool InputProcessor::restore(const std::u32string_view word) {
        reset();
        for (const char32_t c: method_->keysFor(word)) {
            feedChar(c);
        }
        if (fromUtf8(preedit()) == word) {
            return true;
        }
        if (const Syllable fixed = withLoneUo(syl_); !literal_ && fixed.compose(cfg_.newToneStyle) == word) {
            syl_ = fixed; // "thuở": phim "thuowr" ra "thưở", sua lai cho dung chu trong app
            return true;
        }
        reset();
        return false;
    }

    // BUFFER HIỆN TẠI DƯỚI DẠNG UTF8
    std::string InputProcessor::preedit() const {
        if (literal_) {
            return toUtf8(flat_);
        }

        if (delayedMark_ && !syl_.toneOk()) {
            return toUtf8(flat_);
        }
        return toUtf8(syl_.compose(cfg_.newToneStyle));
    }

    Result InputProcessor::show() const {
        return {.action = Action::UPDATE_PREEDIT, .text = preedit()};
    }

    // Chu chot khi het tu (Space, dau cau, Enter, Tab). Tu khong thanh tieng Viet thi tra lai
    // cac phim da go: "user" dang hien "ủe" -> chot "user".
    std::string InputProcessor::finishedWord() const {
        if (!cfg_.spellCheck) {
            return preedit();
        }
        if (!syl_.initialOk()) {
            return toUtf8(raw_); // "class": "cl" khong la phu am dau -> giu ca "ss", khong gop thanh "clas"
        }
        if (literal_) {
            return preedit();
        }
        if (!syl_.isVietnamese()) {
            return toUtf8(flat_);
        }
        return toUtf8(withLoneUo(syl_).compose(cfg_.newToneStyle)); // "thuowr " -> "thuở "
    }

    // XỬ LÝ 1 PHÍM KÝ TỰ: TRANSFORM HOẶC APPEND
    void InputProcessor::feedChar(const char32_t orig) {
        const char32_t low = toLowerVi(orig);
        const bool upper = low != orig;
        raw_ += orig; // giu phim goc cho ESCAPE va replay

        if (literal_) {
            flat_ += orig; // tu da vo: chi noi them de hien/commit
            return;
        }

        bool transformed = false;
        if (const auto tf = method_->match(syl_, low)) {
            transformed = true;
            switch (tf->kind) {
                case Transform::Kind::TONE:
                    syl_.tone = tf->value;
                    break;

                case Transform::Kind::CANCEL_TONE:
                    eraseLastKey(flat_, low); // "ff" -> con MOT f trong flat
                    syl_.tone = 0;
                    syl_.pushCoda(low, upper);
                    break;

                case Transform::Kind::MARK:
                    if (tf->value == MARK_DSTROKE) {
                        syl_.initial = U"đ";
                    } else {
                        if (!syl_.coda.empty()) {
                            delayedMark_ = true; // "dat" + a, "goc" + o
                        }
                        applyMarkToVowel(syl_.vowel, tf->value, syl_.initial);
                    }
                    break;

                case Transform::Kind::CANCEL_MARK:
                    eraseLastKey(flat_, low); // "aaa" -> flat "aa"
                    delayedMark_ = false;
                    if (tf->value == MARK_DSTROKE) {
                        syl_.initial = U"d";
                        syl_.pushCoda(low, upper);
                    } else {
                        for (auto& c: syl_.vowel) {
                            c = stripMark(c);
                        }
                        syl_.pushVowel(low, upper);
                    }
                    break;

                case Transform::Kind::NONE:
                    transformed = false;
                    break;
            }
        }

        if (!transformed) {
            switch (low) {
                case U'a':
                case U'e':
                case U'i':
                case U'o':
                case U'u':
                    if (syl_.vowel.empty() && syl_.initial == U"q") {
                        syl_.pushInitial(low, upper);
                        break;
                    }
                    [[fallthrough]];
                case U'y':
                    if (syl_.coda.empty()) {
                        syl_.pushVowel(low, upper);
                    } else {
                        syl_.pushCoda(low, upper);
                    }
                    break;
                default:
                    if (syl_.vowel.empty()) {
                        syl_.pushInitial(low, upper);
                    } else {
                        syl_.pushCoda(low, upper);
                    }
                    break;
            }
        }
        flat_ += orig; // moi phim deu vao flat — tone key phai hien lai neu tu vo (kafka)
        if (cfg_.spellCheck && !syl_.structureOk()) {
            literal_ = true;
        }
    }

    Result InputProcessor::process(const KeyInput key) {
        // Helper: chot chu dang go + van chuyen phim goc cho app
        const auto commitAndForward = [this](std::string text) {
            Result r{.action = Action::COMMIT, .text = std::move(text)};
            r.forwardKey = true;
            reset();
            return r;
        };

        if (key.ctrlOrAlt) {
            if (raw_.empty()) {
                return {.action = Action::PASS_THROUGH, .text = ""};
            }
            return commitAndForward(preedit()); // Ctrl+S giua chung: chot chu, app van nhan Ctrl+S
        }

        using S = KeyInput::Special;
        switch (key.special) {
            case S::BACKSPACE: {
                if (raw_.empty()) {
                    return {.action = Action::PASS_THROUGH, .text = ""};
                }
                // App tu xoa (giu phim thi app tu lap phim — bo go khong nuot lan nhan dau);
                // bo go quen tu dang go. Go tiep thi addon nap lai tu bang restore().
                return commitAndForward(preedit());
            }

            case S::DELETE: {
                if (raw_.empty()) {
                    return {.action = Action::PASS_THROUGH, .text = ""};
                }
                if (syl_.tone == 0) {
                    return commitAndForward(preedit()); // khong co dau -> chot chu, app tu xoa ben phai
                }
                syl_.tone = 0;
                return show();
            }

            case S::SPACE: {
                if (raw_.empty()) {
                    return {.action = Action::PASS_THROUGH, .text = ""};
                }
                // COMMIT THÊM KHOẢNG TRẮNG
                Result r{.action = Action::COMMIT, .text = finishedWord() + " "};
                reset();
                return r;
            }

            case S::ENTER:
            case S::TAB: {
                if (raw_.empty()) {
                    return {.action = Action::PASS_THROUGH, .text = ""};
                }
                // Commit chu, roi van chuyen phim goc cho app
                // (Enter co the la "gui tin nhan", Tab la nhay o — khong duoc nuot)
                return commitAndForward(finishedWord());
            }

            case S::ESCAPE: {
                if (raw_.empty()) {
                    return {.action = Action::PASS_THROUGH, .text = ""};
                }
                Result r{.action = Action::COMMIT, .text = toUtf8(raw_)};
                reset();
                return r;
            }

            case S::NONE:
                break;
        }

        if (key.ch == 0) {
            if (raw_.empty()) {
                return {.action = Action::PASS_THROUGH, .text = ""};
            }
            return commitAndForward(preedit());
        }

        // Dau cau, chu so...: ket thuc tu nhu Space ("vieetj." -> "việt."), khong ghep vao am tiet.
        const bool latinLetter = (key.ch >= U'a' && key.ch <= U'z') || (key.ch >= U'A' && key.ch <= U'Z');
        if (!latinLetter) {
            if (raw_.empty()) {
                return {.action = Action::PASS_THROUGH, .text = ""};
            }
            Result r{.action = Action::COMMIT, .text = finishedWord() + toUtf8(std::u32string(1, key.ch))};
            reset();
            return r;
        }

        feedChar(key.ch);
        return show();
    }
} // namespace engine
