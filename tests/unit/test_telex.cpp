// LUAT GO TELEX: go chuoi phim nao thi app hien chu gi.
#include "helpers.h"

using test::expectTyping;

TEST(Telex, Tones) {
    expectTyping({
            {"as", "á"},
            {"af", "à"},
            {"ar", "ả"},
            {"ax", "ã"},
            {"aj", "ạ"},
    });
}

TEST(Telex, VowelMarks) {
    expectTyping({
            {"aa", "â"},
            {"aw", "ă"},
            {"ee", "ê"},
            {"oo", "ô"},
            {"ow", "ơ"},
            {"uw", "ư"},
            {"dd", "đ"},
    });
}

TEST(Telex, MarkThenTone) {
    expectTyping({
            {"aas", "ấ"},
            {"aws", "ắ"},
            {"ows", "ớ"},
    });
}

TEST(Telex, MarkTypedAfterFinalConsonant) {
    expectTyping({
            {"gocso", "gốc"},
            {"gocos", "gốc"},
            {"goocs", "gốc"},
            {"nhatas", "nhất"},
    });
}

TEST(Telex, RepeatedKeyCancels) {
    expectTyping({
            {"aaa", "aa"},
            {"muaww", "muaw"},
            {"huowngw", "huowng"},
            {"uwaw", "uaw"},
            {"kaffka", "kafka"},
    });
}

TEST(Telex, CommonWords) {
    expectTyping({
            {"toans", "toán"},
            {"hocj", "học"},
            {"ngoaij", "ngoại"},
            {"quar", "quả"},
            {"gias", "giá"},
            {"ddoongf", "đồng"},
            {"tieengs", "tiếng"},
            {"dduwowcj", "được"},
            {"nguwowfi", "người"},
            {"nguowif", "người"},
    });
}

TEST(Telex, UoPairTakesHornOnBoth) {
    expectTyping({
            {"huowng", "hương"},
            {"huowngs", "hướng"},
            {"quowr", "quở"},
            {"quowfn", "quờn"},
    });
}

TEST(Telex, UaPairTakesHornOnU) {
    expectTyping({
            {"muaw", "mưa"},
            {"ruawr", "rửa"},
            {"cuawr", "cửa"},
            {"chuaws", "chứa"},
            {"giuawx", "giữa"},
            {"duwaf", "dừa"},
    });
}

TEST(Telex, QuTakesBreveOnA) {
    expectTyping({
            {"quawng", "quăng"},
            {"quawns", "quắn"},
            {"xoawn", "xoăn"},
    });
}

TEST(Telex, ToneStyle) {
    expectTyping({{"hoas", "hoá"}}, {.newToneStyle = true});
    expectTyping({{"hoas", "hóa"}}, {.newToneStyle = false});
}

TEST(Telex, KeepsLetterCase) {
    expectTyping({
            {"Vieetj", "Việt"},
            {"VIEETJ", "VIỆT"},
            {"DDoongf", "Đồng"},
            {"Hoaf", "Hoà"},
            {"Kaffka", "Kafka"},
    });
}

TEST(Telex, NonVietnameseWordsStayLiteral) {
    expectTyping({
            {"data", "data"},
            {"kafka", "kafka"},
            {"KAFKA", "KAFKA"},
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
