#pragma once
// Công cụ chung cho test: chuỗi phím, app giả lập, phiên gõ.
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "direct_output.h"
#include "engine.h"
#include "framework.h"
#include "input_method.h"

namespace engine {
    /// Viết Edit thành chữ để EXPECT_EQ in ra khi so sánh sai.
    ///
    /// Ví dụ: {backspaces = 2, insert = "ệt", consumeKey = true}
    /// -> "{backspaces=2, insert=\"ệt\", consumeKey=true}".
    ///
    /// @param e  Edit cần in.
    /// @return Chữ để in.
    inline std::string toString(const Edit& e) {
        return "{backspaces=" + std::to_string(e.backspaces) + ", insert=\"" + e.insert +
               "\", consumeKey=" + (e.consumeKey ? "true" : "false") + "}";
    }
} // namespace engine

namespace test {
    using engine::KeyInput;

    /// Đọc chuỗi phím: mô tả người dùng gõ gì, trên một dòng.
    ///
    ///   chữ/số/dấu   -> phím ký tự        ' '      -> Space
    ///   <BS> <DEL> <ESC> <ENTER> <TAB>   -> phím đặc biệt
    ///   <LEFT>       -> phím không phải ký tự (mũi tên, Home...)
    ///   <C-x>        -> Ctrl+x
    ///
    /// Ví dụ: "mas <BS><C-s>" -> m, a, s, Space, Backspace, Ctrl+S.
    ///
    /// @param script  Chuỗi phím.
    /// @return Danh sách phím.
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
                    // ch = 0, special = NONE: phím không phải ký tự.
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

    /// Gõ chuỗi phím vào processor.
    ///
    /// Ví dụ: press(p, "mas ") -> {COMMIT, "má "}.
    ///
    /// @param p       Bộ xử lý phím.
    /// @param script  Chuỗi phím, xem parseKeys().
    /// @return Result của phím cuối.
    inline engine::Result press(engine::InputProcessor& p, const std::string_view script) {
        engine::Result last;
        for (const KeyInput& k: parseKeys(script)) {
            last = p.process(k);
        }
        return last;
    }

    /// App giả lập: ô nhập liệu có con trỏ ở cuối.
    ///
    /// Nhận Backspace giả và commit từ bộ gõ, và tự xử lý các phím bộ gõ trả lại (consumeKey = false).
    /// Ví dụ: app có "viet", erase(2) rồi insert("ệt") -> "việt".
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

        /// App tự xử lý phím gốc như khi không có bộ gõ.
        ///
        /// Ví dụ: 'a' -> thêm "a"; Backspace -> xoá 1 ký tự; Enter -> thêm "\n"; Ctrl+S -> không làm gì.
        ///
        /// @param k  Phím app nhận.
        void receiveKey(const KeyInput& k) {
            using S = KeyInput::Special;
            if (k.ctrlOrAlt) {
                return; // Phím tắt (Ctrl+S...) không chèn chữ.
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
                    return; // Con trỏ ở cuối: Delete không có gì để xoá.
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

    /// Loại app giả lập.
    enum class App {
        SurroundingText,        // Ô nhập GTK/Qt, trình duyệt: bộ gõ đọc được chữ trước con trỏ.
        LaggingSurroundingText, // LibreOffice Writer: surrounding text chậm một phím.
        Terminal,               // Không có surrounding text.
    };

    /// Phiên gõ: InputProcessor + DirectOutput + FakeApp, nối y hệt như addon.
    ///
    /// Kiểm tra cái người dùng thấy trong app, không phải trạng thái bên trong.
    /// Ví dụ: Session().type("vieetj ").screen() -> "việt ".
    class Session {
    public:
        explicit Session(const App app = App::SurroundingText, const engine::Config cfg = {}) :
            app_kind_(app), processor_(engine::makeTelex(), cfg) {}

        Session& type(const std::string_view script) {
            for (const KeyInput& k: parseKeys(script)) {
                // Như addon: trước chữ cái, nạp lại từ ngay trước con trỏ (nếu app hỗ trợ).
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
                // Bất biến: chữ DirectOutput nhớ là đã hiện phải nằm ngay trước con trỏ.
                EXPECT_TRUE(app_.text().ends_with(output_.shown()));
            }
            return *this;
        }

        /// Đổi focus, click chuột: Fcitx5 gọi reset().
        ///
        /// Ví dụ: type("viee"), focusLost(), type("j") -> "viêj" (không nạp lại được từ cũ).
        void focusLost() {
            processor_.reset();
            output_.reset();
        }

        /// App tự gọi reset giữa chừng từ (Firefox: sau mọi phím nó tự xử lý).
        ///
        /// Ví dụ: type("viee"), appReset(), type("tj") -> "việt" (vẫn nạp lại được từ).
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
        std::u32string textBeforeLastKey_; // Surrounding text mà app "chậm" báo cho bộ gõ.
        engine::Edit lastEdit_;
        engine::Result lastResult_;
    };

    /// Gõ chuỗi phím vào một app trống.
    ///
    /// Ví dụ: typed("vieetj.") -> "việt.".
    ///
    /// @param script  Chuỗi phím, xem parseKeys().
    /// @param cfg     Tuỳ chọn bộ gõ.
    /// @return Nội dung app.
    inline std::string typed(const std::string_view script, const engine::Config cfg = {}) {
        return Session(App::SurroundingText, cfg).type(script).screen();
    }

    /// Một dòng trong test dạng bảng: gõ `keys` thì app hiện `expected`.
    ///
    /// Ví dụ: {.keys = "as", .expected = "á"}.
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
