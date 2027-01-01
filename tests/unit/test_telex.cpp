// LUAT GO TELEX: go chuoi phim nao thi app hien chu gi.
#include "helpers.h"

using test::expectTyping;

TEST(Telex, Tones) {
    expectTyping({
            {.keys = "as", .expected = "á"},
            {.keys = "af", .expected = "à"},
            {.keys = "ar", .expected = "ả"},
            {.keys = "ax", .expected = "ã"},
            {.keys = "aj", .expected = "ạ"},
    });
}

TEST(Telex, VowelMarks) {
    expectTyping({
            {.keys = "aa", .expected = "â"},
            {.keys = "aw", .expected = "ă"},
            {.keys = "ee", .expected = "ê"},
            {.keys = "oo", .expected = "ô"},
            {.keys = "ow", .expected = "ơ"},
            {.keys = "uw", .expected = "ư"},
            {.keys = "dd", .expected = "đ"},
    });
}

TEST(Telex, MarkThenTone) {
    expectTyping({
            {.keys = "aas", .expected = "ấ"},
            {.keys = "aws", .expected = "ắ"},
            {.keys = "ows", .expected = "ớ"},
    });
}

TEST(Telex, MarkTypedAfterFinalConsonant) {
    expectTyping({
            {.keys = "gocso", .expected = "gốc"},
            {.keys = "gocos", .expected = "gốc"},
            {.keys = "goocs", .expected = "gốc"},
            {.keys = "nhatas", .expected = "nhất"},
    });
}

// Dau mu go SAU nguyen am khac cua van: "hoi" + o -> "hôi", ke ca khi da co thanh.
TEST(Telex, CircumflexReachesBackOverVowel) {
    expectTyping({
            {.keys = "hoijo", .expected = "hội"},
            {.keys = "hoio", .expected = "hôi"},
            {.keys = "toios", .expected = "tối"},
            {.keys = "toiso", .expected = "tối"},
            {.keys = "tuoios", .expected = "tuối"},
            {.keys = "caua", .expected = "câu"},
            {.keys = "cauaf", .expected = "cầu"},
            {.keys = "taya", .expected = "tây"},
            {.keys = "keue", .expected = "kêu"},
            {.keys = "kieue", .expected = "kiêu"},
            {.keys = "yeue", .expected = "yêu"},
    });
}

// Chi khi ra van tieng Viet co dau mu: "hoa" + o khong thanh "hôa".
TEST(Telex, CircumflexReachBackNeedsValidVowel) {
    expectTyping({
            {.keys = "hoao", .expected = "hoao"},
            {.keys = "booong", .expected = "boong"},
            {.keys = "hooij", .expected = "hội"},
    });
}

TEST(Telex, RepeatedKeyCancels) {
    expectTyping({
            {.keys = "aaa", .expected = "aa"},
            {.keys = "muaww", .expected = "muaw"},
            {.keys = "huowngw", .expected = "huowng"},
            {.keys = "uwaw", .expected = "uaw"},
            {.keys = "kaffka", .expected = "kafka"},
    });
}

TEST(Telex, CommonWords) {
    expectTyping({
            {.keys = "toans", .expected = "toán"},
            {.keys = "hocj", .expected = "học"},
            {.keys = "ngoaij", .expected = "ngoại"},
            {.keys = "quar", .expected = "quả"},
            {.keys = "gias", .expected = "giá"},
            {.keys = "ddoongf", .expected = "đồng"},
            {.keys = "tieengs", .expected = "tiếng"},
            {.keys = "dduwowcj", .expected = "được"},
            {.keys = "nguwowfi", .expected = "người"},
            {.keys = "nguowif", .expected = "người"},
    });
}

TEST(Telex, UoPairTakesHornOnBoth) {
    expectTyping({
            {.keys = "huowng", .expected = "hương"},
            {.keys = "huowngs", .expected = "hướng"},
            {.keys = "quowr", .expected = "quở"},
            {.keys = "quowfn", .expected = "quờn"},
    });
}

TEST(Telex, UaPairTakesHornOnU) {
    expectTyping({
            {.keys = "muaw", .expected = "mưa"},
            {.keys = "ruawr", .expected = "rửa"},
            {.keys = "cuawr", .expected = "cửa"},
            {.keys = "chuaws", .expected = "chứa"},
            {.keys = "giuawx", .expected = "giữa"},
            {.keys = "duwaf", .expected = "dừa"},
    });
}

TEST(Telex, QuTakesBreveOnA) {
    expectTyping({
            {.keys = "quawng", .expected = "quăng"},
            {.keys = "quawns", .expected = "quắn"},
            {.keys = "xoawn", .expected = "xoăn"},
    });
}

TEST(Telex, ToneStyle) {
    expectTyping({{.keys = "hoas", .expected = "hoá"}}, {.newToneStyle = true});
    expectTyping({{.keys = "hoas", .expected = "hóa"}}, {.newToneStyle = false});
}

TEST(Telex, KeepsLetterCase) {
    expectTyping({
            {.keys = "Vieetj", .expected = "Việt"},
            {.keys = "VIEETJ", .expected = "VIỆT"},
            {.keys = "DDoongf", .expected = "Đồng"},
            {.keys = "Hoaf", .expected = "Hoà"},
            {.keys = "Kaffka", .expected = "Kafka"},
    });
}

TEST(Telex, NonVietnameseWordsStayLiteral) {
    expectTyping({
            {.keys = "data", .expected = "data"},
            {.keys = "kafka", .expected = "kafka"},
            {.keys = "KAFKA", .expected = "KAFKA"},
    });
}

TEST(Telex, KeysForRebuildsEveryWord) {
    // keysFor dung de nap lai tu co san trong app: go lai cac phim do phai ra dung tu.
    const auto telex = engine::makeTelex();
    for (const char* word: {"việt", "Việt", "VIỆT", "đường", "người", "hoá", "quả", "giữa", "Đồng", "ươ", "kafka"}) {
        SCOPED_INFO(word);
        const std::string keys = engine::toUtf8(telex->keysFor(engine::fromUtf8(word)));
        EXPECT_EQ(test::typed(keys), std::string(word));
    }
    EXPECT_EQ(engine::toUtf8(telex->keysFor(U"Việt")), std::string("Vieetj"));
    EXPECT_EQ(engine::toUtf8(telex->keysFor(U"đường")), std::string("dduwowngf"));
}

TEST(Telex, KeysForCancelsCircumflexOnDoubleO) {
    const auto telex = engine::makeTelex();
    EXPECT_EQ(engine::toUtf8(telex->keysFor(U"xoong")), std::string("xooong"));
    EXPECT_EQ(engine::toUtf8(telex->keysFor(U"thuở")), std::string("thuowr")); // restore() sua "ươ" -> "uơ"
}
