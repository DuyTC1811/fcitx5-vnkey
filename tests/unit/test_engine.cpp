// Cơ chế InputProcessor: Action/Result từng loại phím, cấu hình, literal, Backspace, vòng đời bộ đệm.
// Luật Telex đã có test_telex.cpp; ở đây Telex chỉ là ví dụ.
#include "helpers.h"

using engine::Action;
using engine::Config;
using engine::InputProcessor;
using engine::makeTelex;
using test::press;

TEST(Engine, LetterUpdatesComposition) {
    InputProcessor p(makeTelex());
    const auto r = press(p, "a");
    EXPECT_EQ(r.action, Action::UPDATE_PREEDIT);
    EXPECT_EQ(r.text, std::string("a"));
    EXPECT_FALSE(r.forwardKey);
}

TEST(Engine, KeysOnEmptyBufferPassThrough) {
    for (const char* key: {"<BS>", "<DEL>", " ", "<ENTER>", "<TAB>", "<ESC>", "<LEFT>", "<C-s>"}) {
        SCOPED_INFO(key);
        InputProcessor p(makeTelex());
        EXPECT_EQ(press(p, key).action, Action::PASS_THROUGH);
    }
}

TEST(Engine, SpaceCommitsWordWithSpace) {
    InputProcessor p(makeTelex());
    const auto r = press(p, "mas ");
    EXPECT_EQ(r.action, Action::COMMIT);
    EXPECT_EQ(r.text, std::string("má "));
    EXPECT_FALSE(r.forwardKey);
}

TEST(Engine, CommitKeysForwardOriginalKey) {
    // Enter/Tab/Ctrl+.../mũi tên: chốt chữ rồi app vẫn nhận phím gốc.
    for (const char* key: {"<ENTER>", "<TAB>", "<C-s>", "<LEFT>"}) {
        SCOPED_INFO(key);
        InputProcessor p(makeTelex());
        const auto r = press(p, std::string("mas") + key);
        EXPECT_EQ(r.action, Action::COMMIT);
        EXPECT_EQ(r.text, std::string("má"));
        EXPECT_TRUE(r.forwardKey);
    }
}

TEST(Engine, EscapeCommitsRawKeys) {
    InputProcessor p(makeTelex());
    const auto r = press(p, "Vieetj<ESC>");
    EXPECT_EQ(r.action, Action::COMMIT);
    EXPECT_EQ(r.text, std::string("Vieetj"));
    EXPECT_FALSE(r.forwardKey);
}

TEST(Engine, SpellCheckSwitchesToLiteral) {
    InputProcessor on(makeTelex(), Config{.spellCheck = true});
    press(on, "kafk");
    EXPECT_EQ(on.preedit(), std::string("kafk"));

    InputProcessor off(makeTelex(), Config{.spellCheck = false});
    press(off, "kafk");
    EXPECT_EQ(off.preedit(), std::string("kàk"));
}

TEST(Engine, LiteralModeAppendsKeysAsIs) {
    InputProcessor p(makeTelex());
    press(p, "kafks");
    EXPECT_EQ(p.preedit(), std::string("kafks")); // 's' là chữ, không phải dấu sắc.
}

TEST(Engine, LiteralShowsMergedKeysButEscapeGivesRaw) {
    InputProcessor p(makeTelex());
    press(p, "kaffka");
    EXPECT_EQ(p.preedit(), std::string("kafka")); // "ff" gộp còn một "f".
    EXPECT_EQ(press(p, "<ESC>").text, std::string("kaffka"));
}

TEST(Engine, BackspaceHandsKeyToAppAndForgetsWord) {
    // App tự xoá (và tự lặp phím khi giữ nút); bộ gõ chỉ quên từ đang gõ.
    InputProcessor p(makeTelex());
    const auto r = press(p, "mas<BS>");
    EXPECT_EQ(r.action, Action::COMMIT);
    EXPECT_EQ(r.text, std::string("má")); // Chữ đã nằm trong app, không đổi.
    EXPECT_TRUE(r.forwardKey);
    EXPECT_TRUE(p.empty());
}

TEST(Engine, RestoreRebuildsWord) {
    InputProcessor p(makeTelex());
    EXPECT_TRUE(p.restore(U"Viê"));
    EXPECT_EQ(p.preedit(), std::string("Viê"));
    press(p, "tj");
    EXPECT_EQ(p.preedit(), std::string("Việt"));
}

TEST(Engine, RestoreKeepsLiteralWord) {
    InputProcessor p(makeTelex());
    EXPECT_TRUE(p.restore(U"kafka"));
    EXPECT_EQ(p.preedit(), std::string("kafka"));
}

TEST(Engine, RestoreRefusesTextItCannotRebuild) {
    InputProcessor p(makeTelex());
    EXPECT_FALSE(p.restore(U"áá")); // Không gõ ra được bằng Telex.
    EXPECT_TRUE(p.empty());
}

TEST(Engine, DeleteRemovesToneThenForwards) {
    InputProcessor p(makeTelex());
    press(p, "mas");

    const auto first = press(p, "<DEL>");
    EXPECT_EQ(first.action, Action::UPDATE_PREEDIT);
    EXPECT_EQ(first.text, std::string("ma"));

    const auto second = press(p, "<DEL>");
    EXPECT_EQ(second.action, Action::COMMIT);
    EXPECT_TRUE(second.forwardKey);
}

TEST(Engine, EveryCommitClearsBuffer) {
    for (const char* key: {" ", "<ENTER>", "<TAB>", "<ESC>", "<C-s>", "<LEFT>"}) {
        SCOPED_INFO(key);
        InputProcessor p(makeTelex());
        press(p, std::string("kafka") + key);
        EXPECT_EQ(p.preedit(), std::string(""));
        press(p, "mas");
        EXPECT_EQ(p.preedit(), std::string("má")); // Không còn literal, không thừa phím thanh.
    }
}

TEST(Engine, ResetClearsBuffer) {
    InputProcessor p(makeTelex());
    press(p, "mas");
    p.reset();
    EXPECT_EQ(p.preedit(), std::string(""));
    EXPECT_EQ(press(p, "ma").text, std::string("ma"));
}

// ---- Kết thúc từ bằng dấu câu, và từ không phải tiếng Việt ----

TEST(Engine, PunctuationCommitsWordWithKey) {
    for (const char* key: {".", ",", "!", "?", ";", ":", ")", "2", "-"}) {
        SCOPED_INFO(key);
        InputProcessor p(makeTelex());
        const auto r = press(p, std::string("mas") + key);
        EXPECT_EQ(r.action, Action::COMMIT);
        EXPECT_EQ(r.text, std::string("má") + key);
        EXPECT_FALSE(r.forwardKey);
        EXPECT_TRUE(p.empty());
    }
}

TEST(Engine, PunctuationOnEmptyBufferPassesThrough) {
    for (const char* key: {".", ",", "(", "1"}) {
        SCOPED_INFO(key);
        InputProcessor p(makeTelex());
        EXPECT_EQ(press(p, key).action, Action::PASS_THROUGH);
        EXPECT_TRUE(p.empty()); // Dấu câu không bị giữ lại làm đầu từ mới.
    }
}

TEST(Engine, LetterAfterPunctuationStartsNewWord) {
    InputProcessor p(makeTelex());
    press(p, "(");
    EXPECT_EQ(press(p, "mas").text, std::string("má"));
}

TEST(Engine, ForeignWordCommitsRawKeysAtWordEnd) {
    // Đang gõ thấy "ủe"; hết từ (Space, dấu câu, Enter, Tab) thì chốt đúng phím đã gõ.
    for (const char* key: {" ", ".", "<ENTER>", "<TAB>"}) {
        SCOPED_INFO(key);
        InputProcessor p(makeTelex());
        EXPECT_EQ(press(p, "user").text, std::string("ủe"));
        const std::string end = std::string(key) == " " || std::string(key) == "." ? key : "";
        EXPECT_EQ(press(p, key).text, std::string("user") + end);
    }
}

TEST(Engine, ForeignWordKeepsCase) {
    InputProcessor p(makeTelex());
    EXPECT_EQ(press(p, "User ").text, std::string("User "));
    EXPECT_EQ(press(p, "USER ").text, std::string("USER "));
}

TEST(Engine, ForeignInitialKeepsRepeatedKeys) {
    // "ss" bình thường gộp thành "s" (mass -> mas), nhưng "cl" không phải phụ âm đầu tiếng Việt.
    InputProcessor p(makeTelex());
    EXPECT_EQ(press(p, "class ").text, std::string("class "));
    EXPECT_EQ(press(p, "mass ").text, std::string("mas "));
}

TEST(Engine, ForeignInitialDropsCancelledMarkKey) {
    // "show" đang hiện "shơ"; gõ thêm "w" để huỷ dấu -> hiện "show", hết từ phải chốt "show".
    // Phím huỷ dấu chữ (ww, aaa, ddd) không phải chữ của từ, khác "ss" trong "class".
    InputProcessor p(makeTelex());
    EXPECT_EQ(press(p, "show").text, std::string("shơ"));
    EXPECT_EQ(press(p, "w").text, std::string("show"));
    EXPECT_EQ(press(p, " ").text, std::string("show "));
    EXPECT_EQ(press(p, "show ").text, std::string("show "));
    EXPECT_EQ(press(p, "SHOWW ").text, std::string("SHOW "));
    EXPECT_EQ(press(p, "showw<ESC>").text, std::string("showw")); // Esc vẫn trả đúng mọi phím đã gõ.
}

TEST(Engine, BackspaceAndShortcutsNeverRestoreRawKeys) {
    // Chỉ hết từ mới trả phím thô; Backspace/Ctrl/mũi tên giữ chữ đang hiện để app sửa tiếp.
    for (const char* key: {"<BS>", "<C-s>", "<LEFT>"}) {
        SCOPED_INFO(key);
        InputProcessor p(makeTelex());
        EXPECT_EQ(press(p, std::string("user") + key).text, std::string("ủe"));
    }
}

TEST(Engine, SpellCheckOffNeverRestoresRawKeys) {
    InputProcessor p(makeTelex(), Config{.spellCheck = false});
    EXPECT_EQ(press(p, "user ").text, std::string("ủe "));
}

TEST(Engine, LoneUoBecomesUHornOOnlyAtWordEnd) {
    InputProcessor p(makeTelex());
    EXPECT_EQ(press(p, "thuowr").text, std::string("thưở")); // Đang gõ: chưa biết có "ng" theo sau.
    EXPECT_EQ(press(p, " ").text, std::string("thuở "));
}

TEST(Engine, RestoreRebuildsUHornOAndKeepsTyping) {
    InputProcessor p(makeTelex());
    EXPECT_TRUE(p.restore(U"thuơ"));
    EXPECT_EQ(press(p, "r").text, std::string("thuở"));
}

TEST(Engine, ToneStyleAppliesAtWordEnd) {
    InputProcessor oldStyle(makeTelex(), Config{.newToneStyle = false});
    EXPECT_EQ(press(oldStyle, "hoas ").text, std::string("hóa "));
    InputProcessor newStyle(makeTelex(), Config{.newToneStyle = true});
    EXPECT_EQ(press(newStyle, "hoas ").text, std::string("hoá "));
}
