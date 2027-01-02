// Mã hoá UTF-8: toUtf8 / fromUtf8.
#include "helpers.h"

using engine::fromUtf8;
using engine::toUtf8;

TEST(Utf8, EncodesEachByteLength) {
    EXPECT_EQ(toUtf8(U""), std::string(""));
    EXPECT_EQ(toUtf8(U"abc"), std::string("abc"));
    EXPECT_EQ(toUtf8(U"đ"), std::string("\xC4\x91"));         // U+0111, 2 byte.
    EXPECT_EQ(toUtf8(U"ế"), std::string("\xE1\xBA\xBF"));     // U+1EBF, 3 byte.
    EXPECT_EQ(toUtf8(U"😀"), std::string("\xF0\x9F\x98\x80")); // U+1F600, 4 byte.
}

TEST(Utf8, DecodesToCodePoints) {
    EXPECT_TRUE(fromUtf8("").empty());
    EXPECT_TRUE(fromUtf8("Việt") == U"Việt");
    EXPECT_EQ(fromUtf8("Việt").size(), size_t{4});
    EXPECT_TRUE(fromUtf8("\xF0\x9F\x98\x80") == U"😀");
}

TEST(Utf8, RoundTrips) {
    for (const char* s: {"", "ascii", "Tiếng Việt", "đường", "ỨỪỬỮỰ", "😀a"}) {
        SCOPED_INFO(s);
        EXPECT_EQ(toUtf8(fromUtf8(s)), std::string(s));
    }
}

TEST(Utf8, InvalidBytesBecomeReplacementChar) {
    EXPECT_TRUE(fromUtf8("a\xFF"
                         "b") == U"a\uFFFDb"); // Byte đầu không hợp lệ.
    EXPECT_TRUE(fromUtf8("\xC4"
                         "a") == U"\uFFFDa"); // Thiếu byte tiếp theo.
    EXPECT_TRUE(fromUtf8("\xE1\xBA") == U"\uFFFD"); // Cắt ngang ở cuối chuỗi.
}
