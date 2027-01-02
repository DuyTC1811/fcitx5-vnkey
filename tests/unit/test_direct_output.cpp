// Gõ thẳng bằng Backspace giả: diffText, DirectOutput, và cả chuỗi phím -> app.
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

// ---- diffText: chỉ xoá và chèn phần khác nhau ----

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
    // "ệ" là 3 byte UTF-8 nhưng chỉ là một phím Backspace.
    EXPECT_EQ(diffText(U"việt", U"vi").backspaces, 2);
}

// ---- DirectOutput: Result + phím gốc -> Edit ----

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
    // App tự chèn 'v' giống hệt bộ gõ -> trả phím lại, không commit giả.
    DirectOutput out;
    EXPECT_EQ(out.apply(update("v"), key("v")), (Edit{}));
    EXPECT_EQ(out.apply(update("vi"), key("i")), (Edit{}));
    EXPECT_TRUE(out.shown() == U"vi"); // Vẫn nhớ từ đang gõ.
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

// ---- Cả đường ống: chuỗi phím -> InputProcessor -> DirectOutput -> app ----

TEST(Typing, OnlyTransformKeysRewriteText) {
    Session s;
    s.type("vieet");
    EXPECT_EQ(s.lastEdit(), (Edit{})); // 't' đi thẳng vào app.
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
    // Giữ nút: app chỉ tự lặp phím khi chính nó nhận lần nhấn đầu -> bộ gõ không được nuốt phím nào.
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
    EXPECT_EQ(typed("toans<BS>n"), std::string("toán")); // Dấu vẫn còn trên "a".
}

TEST(Typing, ResumeWordAfterCursorMoved) {
    Session s;
    s.type("Vieet ");
    s.type("<BS>j"); // Xoá dấu cách rồi thêm dấu nặng cho từ trước.
    EXPECT_EQ(s.screen(), std::string("Việt"));
}

TEST(Typing, NoResumeAfterSpaceOrPunctuation) {
    EXPECT_EQ(typed("Vieet s"), std::string("Viêt s"));
}

TEST(Typing, LaggingSurroundingTextNeverCorruptsText) {
    // LibreOffice Writer báo chữ trước con trỏ chậm một phím: sau "Cộng " vẫn báo "Cộng".
    // Bộ gõ không được nạp lại "Cộng" rồi xoá mất dấu cách (lỗi "Coongjh").
    Session s(test::App::LaggingSurroundingText);
    s.type("Coongj hoaf xax hooij<ENTER>Vieetj Nam");
    EXPECT_EQ(s.screen(), std::string("Cộng hoà xã hội\nViệt Nam"));
}

TEST(Typing, LaggingSurroundingTextSkipsResumeAfterBackspace) {
    // Surrounding text cũ (còn "t") không khớp chữ bộ gõ biết -> không nạp lại, gõ từ mới.
    Session s(test::App::LaggingSurroundingText);
    s.type("Vieet<BS>tj");
    EXPECT_EQ(s.screen(), std::string("Viêtj"));
}

TEST(Typing, TerminalCannotResumeWord) {
    // Terminal không gửi surrounding text: sau Backspace bộ gõ không biết từ trước.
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
    // Sau khi mất focus, bộ gõ không còn nhớ từ cũ nên không được xoá nó.
    Session s(test::App::Terminal);
    s.type("Vieetj");
    s.focusLost();
    s.type("as");
    EXPECT_EQ(s.screen(), std::string("Việtá"));
}

// ---- Đoạn chữ bộ gõ biết chắc trước con trỏ (kiểm tra surrounding text) ----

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
    // Firefox (module GTK của Fcitx5) gọi reset ngay sau mỗi phím nó tự xử lý.
    Session s;
    for (const char ch: std::string_view("coongj hoaf xax hooij")) {
        s.type(std::string(1, ch));
        s.appReset();
    }
    EXPECT_EQ(s.screen(), std::string("cộng hoà xã hội"));
}

TEST(ResumeWord, AppResetInTerminalNeverDeletesOldWord) {
    // Không có surrounding text thì không nạp lại được: chỉ được gõ tiếp, không xoá chữ cũ.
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
    EXPECT_FALSE(engine::resumeWord(p, out, U"Cộng")); // App chưa cập nhật dấu cách.
    EXPECT_TRUE(p.empty());
}

// ---- Dấu câu và từ không phải tiếng Việt ----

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
    // Mọi từ tiếng Việt gõ xong rồi Space phải giữ nguyên dấu, không bị trả về phím thô.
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
    // Telex không có phím cho "uơ": gõ "thuowr" thấy "thưở", hết từ thì thành "thuở".
    EXPECT_EQ(typed("thuowr "), std::string("thuở "));
    EXPECT_EQ(typed("huow,"), std::string("huơ,"));
    EXPECT_EQ(typed("thuowngf "), std::string("thường ")); // Có phụ âm cuối: giữ "ươ".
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
    // App đang có "huơ" trước con trỏ; gõ thêm thanh hỏi phải ra "huở", không thành "hưở".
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
    // "việt." rồi gõ chữ: từ mới, không nạp lại "việt" qua dấu chấm.
    EXPECT_EQ(typed("vieetj.as"), std::string("việt.á"));
}
