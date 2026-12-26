// GO THANG BANG BACKSPACE GIA: diffText, DirectOutput, va ca chuoi phim -> app.
#include "helpers.h"

using engine::Action;
using engine::diffText;
using engine::DirectOutput;
using engine::Edit;
using engine::Result;
using test::Session;
using test::typed;

// ---- diffText: chi xoa va chen phan khac nhau ----

TEST(DiffText, IdenticalTextNeedsNothing) {
    EXPECT_EQ(diffText(U"việt", U"việt"), (Edit{}));
}

TEST(DiffText, AppendOnlyInserts) {
    EXPECT_EQ(diffText(U"vi", U"vie"), (Edit{.insert = "e"}));
    EXPECT_EQ(diffText(U"", U"a"), (Edit{.insert = "a"}));
}

TEST(DiffText, ReplacesOnlyChangedTail) {
    EXPECT_EQ(diffText(U"viet", U"việt"), (Edit{.backspaces = 2, .insert = "ệt"}));
    EXPECT_EQ(diffText(U"hoa", U"hoá"), (Edit{.backspaces = 1, .insert = "á"}));
    EXPECT_EQ(diffText(U"duowc", U"dươc"), (Edit{.backspaces = 4, .insert = "ươc"}));
}

TEST(DiffText, ShrinkOnlyDeletes) {
    EXPECT_EQ(diffText(U"má", U"m"), (Edit{.backspaces = 1, .insert = ""}));
    EXPECT_EQ(diffText(U"đ", U""), (Edit{.backspaces = 1, .insert = ""}));
}

TEST(DiffText, CountsCodePointsNotBytes) {
    // "ệ" la 3 byte UTF-8 nhung chi la MOT phim Backspace
    EXPECT_EQ(diffText(U"việt", U"vi").backspaces, 2);
}

// ---- DirectOutput: Result + phim goc -> Edit ----

namespace {
    engine::KeyInput key(const std::string_view script) {
        return test::parseKeys(script).at(0);
    }

    Result update(const char* text) {
        return {.action = Action::UPDATE_PREEDIT, .text = text};
    }
} // namespace

TEST(DirectOutput, TransformRewritesChangedTail) {
    DirectOutput out;
    (void) out.apply(update("vie"), key("e"));
    EXPECT_EQ(out.apply(update("viê"), key("e")), (Edit{.backspaces = 1, .insert = "ê", .consumeKey = true}));
}

TEST(DirectOutput, PlainLetterGoesToApp) {
    // App tu chen 'v' giong het bo go -> tra phim lai, khong commit gia
    DirectOutput out;
    EXPECT_EQ(out.apply(update("v"), key("v")), (Edit{}));
    EXPECT_EQ(out.apply(update("vi"), key("i")), (Edit{}));
    EXPECT_TRUE(out.shown() == U"vi"); // van nho tu dang go
}

TEST(DirectOutput, ToneKeyIsNeverPassedThrough) {
    DirectOutput out;
    (void) out.apply(update("ma"), key("a"));
    EXPECT_EQ(out.apply(update("má"), key("s")), (Edit{.backspaces = 1, .insert = "á", .consumeKey = true}));
}

TEST(DirectOutput, BackspaceDeletingOneCharGoesToApp) {
    DirectOutput out;
    (void) out.apply(update("ma"), key("a"));
    EXPECT_EQ(out.apply(update("m"), key("<BS>")), (Edit{}));
}

TEST(DirectOutput, BackspaceRemovingToneRewrites) {
    DirectOutput out;
    (void) out.apply(update("má"), key("s"));
    EXPECT_EQ(out.apply(update("ma"), key("<BS>")), (Edit{.backspaces = 1, .insert = "a", .consumeKey = true}));
}

TEST(DirectOutput, SpaceCommitGoesToApp) {
    DirectOutput out;
    (void) out.apply(update("má"), key("s"));
    EXPECT_EQ(out.apply({.action = Action::COMMIT, .text = "má "}, key(" ")), (Edit{}));
    EXPECT_TRUE(out.shown().empty());
}

TEST(DirectOutput, EscapeRewritesToRawKeys) {
    DirectOutput out;
    (void) out.apply(update("má"), key("s"));
    EXPECT_EQ(out.apply({.action = Action::COMMIT, .text = "mas"}, key("<ESC>")),
              (Edit{.backspaces = 1, .insert = "as", .consumeKey = true}));
}

TEST(DirectOutput, CommitWithForwardLetsAppHaveKey) {
    DirectOutput out;
    (void) out.apply(update("má"), key("s"));
    EXPECT_EQ(out.apply({.action = Action::COMMIT, .text = "má", .forwardKey = true}, key("<ENTER>")),
              (Edit{.insert = "", .consumeKey = false}));
}

TEST(DirectOutput, PassThroughLetsAppHaveKey) {
    DirectOutput out;
    EXPECT_EQ(out.apply(Result{}, key("<LEFT>")), (Edit{}));
}

TEST(DirectOutput, ResetNeverDeletesOldWord) {
    DirectOutput out;
    (void) out.apply(update("vie"), key("e"));
    out.reset();
    EXPECT_EQ(out.apply(update("á"), key("s")), (Edit{.insert = "á", .consumeKey = true}));
}

// ---- Ca duong ong: chuoi phim -> InputProcessor -> DirectOutput -> app ----

TEST(Typing, OnlyTransformKeysRewriteText) {
    Session s;
    s.type("vieet");
    EXPECT_EQ(s.lastEdit(), (Edit{})); // 't' di thang vao app
    s.type("j");
    EXPECT_EQ(s.lastEdit(), (Edit{.backspaces = 2, .insert = "ệt", .consumeKey = true}));
    EXPECT_EQ(s.screen(), std::string("việt"));
}

TEST(Typing, Sentence) {
    EXPECT_EQ(typed("Tieengs Vieetj laf ngoon nguwx"), std::string("Tiếng Việt là ngôn ngữ"));
}

TEST(Typing, BackspaceDeletesOneCharInApp) {
    EXPECT_EQ(typed("mas<BS>"), std::string("m"));
    EXPECT_EQ(typed("Vieetj<BS>"), std::string("Việ"));
}

TEST(Typing, HoldingBackspaceAlwaysReachesApp) {
    // Giu nut: app chi tu lap phim khi chinh no nhan lan nhan dau -> bo go khong duoc nuot phim nao.
    Session s;
    s.type("Vieetj");
    for (int i = 0; i < 6; ++i) {
        s.type("<BS>");
        EXPECT_FALSE(s.lastEdit().consumeKey);
        EXPECT_TRUE(s.lastEdit().empty());
    }
    EXPECT_EQ(s.screen(), std::string(""));
}

TEST(Typing, KeepEditingWordAfterBackspace) {
    EXPECT_EQ(typed("Vieet<BS>tj"), std::string("Việt"));
    EXPECT_EQ(typed("toans<BS>n"), std::string("toán")); // dau van con tren a
}

TEST(Typing, ResumeWordAfterCursorMoved) {
    Session s;
    s.type("Vieet ");
    s.type("<BS>j"); // xoa dau cach roi them dau nang cho tu truoc
    EXPECT_EQ(s.screen(), std::string("Việt"));
}

TEST(Typing, NoResumeAfterSpaceOrPunctuation) {
    EXPECT_EQ(typed("Vieet s"), std::string("Viêt s"));
}

TEST(Typing, TerminalCannotResumeWord) {
    // Terminal khong gui surrounding text: sau Backspace bo go khong biet tu truoc.
    Session s(test::App::Terminal);
    s.type("Vieet<BS>tj");
    EXPECT_EQ(s.screen(), std::string("Viêtj"));
}

TEST(Typing, BackspaceAfterWordGoesToApp) {
    Session s;
    s.type("mas <BS>");
    EXPECT_EQ(s.lastResult().action, Action::PASS_THROUGH);
    EXPECT_EQ(s.screen(), std::string("má"));
}

TEST(Typing, EnterAndTabCommitThenReachApp) {
    EXPECT_EQ(typed("Vieetj<ENTER>"), std::string("Việt\n"));
    EXPECT_EQ(typed("Vieetj<TAB>"), std::string("Việt\t"));
}

TEST(Typing, ShortcutKeepsWord) {
    EXPECT_EQ(typed("Vieetj<C-s>"), std::string("Việt"));
}

TEST(Typing, EscapeRestoresRawKeys) {
    EXPECT_EQ(typed("Vieetj<ESC>"), std::string("Vieetj"));
}

TEST(Typing, DeleteRemovesTone) {
    EXPECT_EQ(typed("mas<DEL>"), std::string("ma"));
}

TEST(Typing, LiteralWordShowsKeysAsTyped) {
    EXPECT_EQ(typed("kafka "), std::string("kafka "));
    EXPECT_EQ(typed("kaffka "), std::string("kafka "));
}

TEST(Typing, FocusLossNeverDeletesOldWord) {
    // Sau khi mat focus, bo go khong con nho tu cu nen khong duoc xoa no.
    Session s(test::App::Terminal);
    s.type("Vieetj");
    s.focusLost();
    s.type("as");
    EXPECT_EQ(s.screen(), std::string("Việtá"));
}
