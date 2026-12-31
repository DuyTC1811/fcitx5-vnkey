#pragma once
// Cong cu chung cho test: chuoi phim, app gia lap, phien go.
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "direct_output.h"
#include "engine.h"
#include "framework.h"
#include "input_method.h"

namespace engine {
    // Cho phep EXPECT_EQ in Edit khi so sanh sai.
    inline std::string toString(const Edit& e) {
        return "{backspaces=" + std::to_string(e.backspaces) + ", insert=\"" + e.insert +
               "\", consumeKey=" + (e.consumeKey ? "true" : "false") + "}";
    }
} // namespace engine

namespace test {
    using engine::KeyInput;

    // ------------------------------------------------------------------------
    // CHUOI PHIM: mo ta nguoi dung go gi, tren mot dong.
    //   chu/so/dau   -> phim ky tu         ' '      -> Space
    //   <BS> <DEL> <ESC> <ENTER> <TAB>    -> phim dac biet
    //   <LEFT>       -> phim khong phai ky tu (mui ten, Home...)
    //   <C-x>        -> Ctrl+x
    // ------------------------------------------------------------------------
    inline std::vector<KeyInput> parseKeys(const std::string_view script) {
        using S = KeyInput::Special;
        std::vector<KeyInput> keys;
        for (size_t i = 0; i < script.size(); ++i) {
            KeyInput k;
            if (script[i] == ' ') {
                k.special = S::SPACE;
            } else if (script[i] != '<') {
                k.ch = static_cast<unsigned char>(script[i]);
            } else {
                const size_t end = script.find('>', i);
                if (end == std::string_view::npos) {
                    throw std::invalid_argument("thieu '>' trong chuoi phim: " + std::string(script));
                }
                const std::string_view tok = script.substr(i + 1, end - i - 1);
                i = end;
                if (tok == "BS") {
                    k.special = S::BACKSPACE;
                } else if (tok == "DEL") {
                    k.special = S::DELETE;
                } else if (tok == "ESC") {
                    k.special = S::ESCAPE;
                } else if (tok == "ENTER") {
                    k.special = S::ENTER;
                } else if (tok == "TAB") {
                    k.special = S::TAB;
                } else if (tok == "LEFT") {
                    // ch = 0, special = NONE
                } else if (tok.size() == 3 && tok.starts_with("C-")) {
                    k.ch = static_cast<unsigned char>(tok[2]);
                    k.ctrlOrAlt = true;
                } else {
                    throw std::invalid_argument("phim khong ro: <" + std::string(tok) + ">");
                }
            }
            keys.push_back(k);
        }
        return keys;
    }

    // Go chuoi phim vao processor, tra ve Result cua phim cuoi.
    inline engine::Result press(engine::InputProcessor& p, const std::string_view script) {
        engine::Result last;
        for (const KeyInput& k: parseKeys(script)) {
            last = p.process(k);
        }
        return last;
    }

    // ------------------------------------------------------------------------
    // APP GIA LAP: o nhap lieu co con tro o cuoi, nhan Backspace gia + commit
    // tu bo go, va tu xu ly cac phim bo go tra lai (consumeKey = false).
    // ------------------------------------------------------------------------
    class FakeApp {
    public:
        void erase(const int count) {
            for (int i = 0; i < count && !text_.empty(); ++i) {
                text_.pop_back();
            }
        }

        void insert(const std::string_view utf8) {
            text_ += engine::fromUtf8(utf8);
        }

        // App tu xu ly phim goc nhu khi khong co bo go.
        void receiveKey(const KeyInput& k) {
            using S = KeyInput::Special;
            if (k.ctrlOrAlt) {
                return; // phim tat (Ctrl+S...) khong chen chu
            }
            switch (k.special) {
                case S::BACKSPACE:
                    erase(1);
                    return;
                case S::SPACE:
                    text_ += U' ';
                    return;
                case S::ENTER:
                    text_ += U'\n';
                    return;
                case S::TAB:
                    text_ += U'\t';
                    return;
                case S::DELETE:
                case S::ESCAPE:
                    return; // con tro o cuoi: Delete khong co gi de xoa
                case S::NONE:
                    if (k.ch != 0) {
                        text_ += k.ch;
                    }
                    return;
            }
        }

        [[nodiscard]] const std::u32string& text() const {
            return text_;
        }

    private:
        std::u32string text_;
    };

    // ------------------------------------------------------------------------
    // PHIEN GO: InputProcessor + DirectOutput + FakeApp, noi y het nhu addon.
    // Kiem tra cai nguoi dung THAY trong app, khong phai trang thai ben trong.
    // ------------------------------------------------------------------------
    enum class App {
        SurroundingText, // o nhap GTK/Qt, trinh duyet: bo go doc duoc chu truoc con tro
        LaggingSurroundingText, // LibreOffice Writer: surrounding text cham MOT phim
        Terminal, // khong surrounding text
    };

    class Session {
    public:
        explicit Session(const App app = App::SurroundingText, const engine::Config cfg = {}) :
            app_kind_(app), processor_(engine::makeTelex(), cfg) {}

        Session& type(const std::string_view script) {
            for (const KeyInput& k: parseKeys(script)) {
                // Nhu addon: truoc chu cai, nap lai tu ngay truoc con tro (neu app ho tro).
                const bool latinLetter = (k.ch >= U'a' && k.ch <= U'z') || (k.ch >= U'A' && k.ch <= U'Z');
                if (app_kind_ != App::Terminal && latinLetter && !k.ctrlOrAlt) {
                    const std::u32string& surrounding =
                            app_kind_ == App::LaggingSurroundingText ? textBeforeLastKey_ : app_.text();
                    engine::resumeWord(processor_, output_, surrounding);
                }
                textBeforeLastKey_ = app_.text();
                lastResult_ = processor_.process(k);
                lastEdit_ = output_.apply(lastResult_, k);
                app_.erase(lastEdit_.backspaces);
                app_.insert(lastEdit_.insert);
                if (!lastEdit_.consumeKey) {
                    app_.receiveKey(k);
                }
                // Bat bien: chu DirectOutput nho la da hien phai nam ngay truoc con tro.
                EXPECT_TRUE(app_.text().ends_with(output_.shown()));
            }
            return *this;
        }

        // Doi focus / click chuot: Fcitx5 goi reset().
        void focusLost() {
            processor_.reset();
            output_.reset();
        }

        // App tu goi reset giua chung tu (Firefox: sau moi phim no tu xu ly).
        void appReset() {
            processor_.reset();
            output_.forgetWord();
        }

        [[nodiscard]] std::string screen() const {
            return engine::toUtf8(app_.text());
        }

        [[nodiscard]] const engine::DirectOutput& output() const {
            return output_;
        }

        [[nodiscard]] const engine::Edit& lastEdit() const {
            return lastEdit_;
        }

        [[nodiscard]] const engine::Result& lastResult() const {
            return lastResult_;
        }

    private:
        App app_kind_;
        engine::InputProcessor processor_;
        engine::DirectOutput output_;
        FakeApp app_;
        std::u32string textBeforeLastKey_; // surrounding text ma app "cham" bao cho bo go
        engine::Edit lastEdit_;
        engine::Result lastResult_;
    };

    // Go chuoi phim vao mot app trong, tra ve noi dung app.
    inline std::string typed(const std::string_view script, const engine::Config cfg = {}) {
        return Session(App::SurroundingText, cfg).type(script).screen();
    }

    // Mot dong trong test dang bang: go `keys` thi app hien `expected`.
    struct TypingCase {
        const char* keys;
        const char* expected;
    };

    inline void expectTyping(const std::vector<TypingCase>& cases, const engine::Config cfg = {}) {
        for (const auto& [keys, expected]: cases) {
            SCOPED_INFO(std::string("go \"") + keys + "\"");
            EXPECT_EQ(typed(keys, cfg), std::string(expected));
        }
    }
} // namespace test
