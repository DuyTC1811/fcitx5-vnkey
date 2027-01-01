// GO THANG BANG BACKSPACE GIA: diffText, DirectOutput, va ca chuoi phim -> app.
#include "helpers.h"

using engine::Action;
using engine::diffText;
using engine::DirectOutput;
using engine::Edit;
using engine::InputProcessor;
using engine::makeTelex;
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

TEST(Typing, LaggingSurroundingTextNeverCorruptsText) {
    // LibreOffice Writer bao chu truoc con tro cham mot phim: sau "Cộng " van bao "Cộng".
    // Bo go khong duoc nap lai "Cộng" roi xoa mat dau cach (loi "Coongjh").
    Session s(test::App::LaggingSurroundingText);
    s.type("Coongj hoaf xax hooij<ENTER>Vieetj Nam");
    EXPECT_EQ(s.screen(), std::string("Cộng hoà xã hội\nViệt Nam"));
}

TEST(Typing, LaggingSurroundingTextSkipsResumeAfterBackspace) {
    // Surrounding text cu (con "t") khong khop chu bo go biet -> khong nap lai, go tu moi.
    Session s(test::App::LaggingSurroundingText);
    s.type("Vieet<BS>tj");
    EXPECT_EQ(s.screen(), std::string("Viêtj"));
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

// ---- Doan chu bo go biet chac truoc con tro (kiem tra surrounding text) ----

TEST(KnownTail, FollowsWordCommitAndBackspace) {
    Session s;
    s.type("Vieetj");
    EXPECT_TRUE(s.output().knownTail() == U"Việt");
    s.type(" ");
    EXPECT_TRUE(s.output().knownTail() == U"Việt ");
    s.type("<BS><BS>");
    EXPECT_TRUE(s.output().knownTail() == U"Việ");
}

TEST(KnownTail, ForgetsAfterEnterOrArrow) {
    for (const char* key: {"<ENTER>", "<LEFT>", "<C-s>"}) {
        SCOPED_INFO(key);
        Session s;
        s.type(std::string("Vieetj") + key);
        EXPECT_TRUE(s.output().knownTail().empty());
    }
}

TEST(ResumeWord, SurvivesAppResetAfterEveryKey) {
    // Firefox (module GTK cua Fcitx5) goi reset ngay sau moi phim no tu xu ly.
    Session s;
    for (const char ch: std::string_view("coongj hoaf xax hooij")) {
        s.type(std::string(1, ch));
        s.appReset();
    }
    EXPECT_EQ(s.screen(), std::string("cộng hoà xã hội"));
}

TEST(ResumeWord, AppResetInTerminalNeverDeletesOldWord) {
    // Khong co surrounding text thi khong nap lai duoc: chi duoc go tiep, khong xoa chu cu.
    Session s(test::App::Terminal);
    s.type("Vieetj");
    s.appReset();
    s.type("as");
    EXPECT_EQ(s.screen(), std::string("Việtá"));
}

TEST(ResumeWord, RefusesStaleSurroundingText) {
    InputProcessor p(makeTelex());
    DirectOutput out;
    (void) out.apply(Result{.action = Action::COMMIT, .text = "Cộng ", .forwardKey = false}, key(" "));
    EXPECT_FALSE(engine::resumeWord(p, out, U"Cộng")); // app chua cap nhat dau cach
    EXPECT_TRUE(p.empty());
}

// ---- Dau cau va tu khong phai tieng Viet ----

TEST(Typing, PunctuationEndsWordAndKeepsMarks) {
    for (const auto app: {test::App::SurroundingText, test::App::LaggingSurroundingText, test::App::Terminal}) {
        EXPECT_EQ(Session(app).type("vieetj.").screen(), std::string("việt."));
        EXPECT_EQ(Session(app).type("chaof banj, tooi laf").screen(), std::string("chào bạn, tôi là"));
        EXPECT_EQ(Session(app).type("dduwowcj!").screen(), std::string("được!"));
    }
}

TEST(Typing, NonVietnameseWordKeepsRawKeys) {
    for (const auto app: {test::App::SurroundingText, test::App::LaggingSurroundingText, test::App::Terminal}) {
        EXPECT_EQ(Session(app).type("user ").screen(), std::string("user "));
    }
}

TEST(Typing, RealVietnameseWordsSurviveWordEnd) {
    // Moi tu tieng Viet go xong roi Space phai giu nguyen dau, khong bi tra ve phim tho.
    const auto telex = engine::makeTelex();
    for (const char* word: {"việt",  "giữa",  "quốc",  "người",  "khuỷu", "nguyễn", "thuở",  "hươu",  "khoèo",
                            "ngoáo", "toẹt",  "loắt",  "thuê",   "quậy",  "yêu",    "yến",   "oải",   "ỉa",
                            "gì",    "giường", "khuya", "huơ",    "của",   "ừ",      "đường", "nghiêng", "xoong",
                            "Việt",  "ĐƯỢC",  "chào",  "bạn",    "tôi",   "là",     "hoà",   "quyển", "uyên"}) {
        SCOPED_INFO(word);
        const std::string keys = engine::toUtf8(telex->keysFor(engine::fromUtf8(word)));
        EXPECT_EQ(test::typed(keys + " "), std::string(word) + " ");
        EXPECT_EQ(test::typed(keys + ","), std::string(word) + ",");
    }
}

TEST(Typing, EnglishWordsKeepRawKeys) {
    for (const char* word: {"user ", "fix ", "class ", "for ", "Users.", "refresh ", "wifi ", "flex,"}) {
        SCOPED_INFO(word);
        EXPECT_EQ(test::typed(word), std::string(word));
    }
}

TEST(Typing, LoneUoBecomesUHornO) {
    // Telex khong co phim cho "uơ": go "thuowr" thay "thưở", het tu thi thanh "thuở".
    EXPECT_EQ(typed("thuowr "), std::string("thuở "));
    EXPECT_EQ(typed("huow,"), std::string("huơ,"));
    EXPECT_EQ(typed("thuowngf "), std::string("thường ")); // co phu am cuoi: giu "ươ"
    EXPECT_EQ(typed("nguwowif "), std::string("người "));
}

TEST(ResumeWord, RebuildsUHornOAndDoubleO) {
    for (const char* word: {"thuở", "huơ", "xoong", "boong"}) {
        SCOPED_INFO(word);
        engine::InputProcessor p(engine::makeTelex());
        EXPECT_TRUE(p.restore(engine::fromUtf8(word)));
        EXPECT_EQ(p.preedit(), std::string(word));
    }
}

TEST(ResumeWord, ContinuesWordWithUHornO) {
    // App dang co "huơ" truoc con tro; go them thanh hoi phai ra "huở", khong thanh "hưở".
    EXPECT_EQ(typed("huow <BS>r"), std::string("huở"));
}

TEST(Typing, MixedSentenceInEveryApp) {
    for (const auto app: {test::App::SurroundingText, test::App::LaggingSurroundingText, test::App::Terminal}) {
        EXPECT_EQ(Session(app).type("Tooi dduwowcj user goij, thuowr ddos (vieetj).").screen(),
                  std::string("Tôi được user gọi, thuở đó (việt)."));
    }
}

TEST(Typing, ForeignWordThenEnterSendsRawWord) {
    EXPECT_EQ(typed("user<ENTER>"), std::string("user\n"));
    EXPECT_EQ(Session(test::App::Terminal).type("fix<ENTER>").screen(), std::string("fix\n"));
}

TEST(Typing, NoResumeIntoPunctuation) {
    // "việt." roi go chu: tu moi, khong nap lai "việt" qua dau cham.
    EXPECT_EQ(typed("vieetj.as"), std::string("việt.á"));
}
