// CO CHE InputProcessor: Action/Result tung loai phim, cau hinh, literal, backspace, vong doi buffer.
// Luat telex da co test_telex.cpp; o day telex chi la vi du.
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
    // Enter/Tab/Ctrl+.../mui ten: chot chu roi app VAN nhan phim goc.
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
    EXPECT_EQ(p.preedit(), std::string("kafks")); // 's' la chu, khong phai dau sac
}

TEST(Engine, LiteralShowsMergedKeysButEscapeGivesRaw) {
    InputProcessor p(makeTelex());
    press(p, "kaffka");
    EXPECT_EQ(p.preedit(), std::string("kafka")); // "ff" gop con mot f
    EXPECT_EQ(press(p, "<ESC>").text, std::string("kaffka"));
}

TEST(Engine, BackspaceHandsKeyToAppAndForgetsWord) {
    // App tu xoa (va tu lap phim khi giu nut); bo go chi quen tu dang go.
    InputProcessor p(makeTelex());
    const auto r = press(p, "mas<BS>");
    EXPECT_EQ(r.action, Action::COMMIT);
    EXPECT_EQ(r.text, std::string("má")); // chu da nam trong app, khong doi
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
    EXPECT_FALSE(p.restore(U"áá")); // khong go ra duoc bang telex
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
        EXPECT_EQ(p.preedit(), std::string("má")); // khong con literal, khong thua tone
    }
}

TEST(Engine, ResetClearsBuffer) {
    InputProcessor p(makeTelex());
    press(p, "mas");
    p.reset();
    EXPECT_EQ(p.preedit(), std::string(""));
    EXPECT_EQ(press(p, "ma").text, std::string("ma"));
}
