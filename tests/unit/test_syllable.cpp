// Âm tiết: kiểm tra hợp lệ (phụ âm đầu, vần, phụ âm cuối), vị trí dấu thanh, ghép chữ.
#include "helpers.h"
#include "syllable.h"

namespace {
    // Dựng âm tiết từ các phần (chữ thường). Ví dụ: syllable("ng", "ươ", "i", 2) = "người".
    engine::Syllable syllable(const std::u32string_view initial, const std::u32string_view vowel,
                              const std::u32string_view coda = U"", const int tone = 0) {
        engine::Syllable s;
        for (const char32_t c: initial) {
            s.pushInitial(c, false);
        }
        for (const char32_t c: vowel) {
            s.pushVowel(c, false);
        }
        for (const char32_t c: coda) {
            s.pushCoda(c, false);
        }
        s.tone = tone;
        return s;
    }

    std::string composed(const engine::Syllable& s, const bool newToneStyle = true) {
        return engine::toUtf8(s.compose(newToneStyle));
    }
} // namespace

TEST(Syllable, InitialOkAcceptsVietnameseConsonants) {
    for (const auto initial:
         {U"", U"b", U"ch", U"đ", U"gh", U"gi", U"kh", U"ng", U"ngh", U"nh", U"ph", U"qu", U"th", U"tr"}) {
        SCOPED_INFO(engine::toUtf8(initial));
        EXPECT_TRUE(syllable(initial, U"a").initialOk());
    }
}

TEST(Syllable, InitialOkRejectsForeignConsonants) {
    for (const auto initial: {U"f", U"j", U"w", U"z", U"cl", U"fl", U"str", U"br"}) {
        SCOPED_INFO(engine::toUtf8(initial));
        EXPECT_FALSE(syllable(initial, U"a").initialOk());
    }
}

TEST(Syllable, IsVietnameseAcceptsRealSyllables) {
    EXPECT_TRUE(syllable(U"v", U"iê", U"t", 5).isVietnamese());  // việt
    EXPECT_TRUE(syllable(U"ng", U"ươi", U"", 2).isVietnamese()); // người
    EXPECT_TRUE(syllable(U"g", U"iưa", U"", 4).isVietnamese());  // giữa: "gi" là phụ âm đầu.
    EXPECT_TRUE(syllable(U"qu", U"ô", U"c", 1).isVietnamese());  // quốc
    EXPECT_TRUE(syllable(U"kh", U"uyu", U"", 3).isVietnamese()); // khuỷu
    EXPECT_TRUE(syllable(U"th", U"uơ", U"", 3).isVietnamese());  // thuở
    EXPECT_TRUE(syllable(U"", U"yêu").isVietnamese());           // yêu
    EXPECT_TRUE(syllable(U"x", U"oo", U"ng").isVietnamese());    // xoong
}

TEST(Syllable, IsVietnameseRejectsForeignWords) {
    EXPECT_FALSE(syllable(U"", U"ue", U"", 3).isVietnamese()); // "user" -> ủe
    EXPECT_FALSE(syllable(U"f", U"i", U"", 4).isVietnamese()); // "fix" -> fĩ
    EXPECT_FALSE(syllable(U"h", U"ea").isVietnamese());        // Không có vần "ea".
    EXPECT_FALSE(syllable(U"t", U"a", U"x").isVietnamese());   // Không có phụ âm cuối "x".
    EXPECT_FALSE(syllable(U"t", U"").isVietnamese());          // Chưa có nguyên âm.
}

TEST(Syllable, ToneGoesOnMarkedVowel) {
    EXPECT_EQ(composed(syllable(U"ng", U"ươ", U"ng", 2)), std::string("ngường"));
    EXPECT_EQ(composed(syllable(U"v", U"iê", U"t", 5)), std::string("việt"));
    EXPECT_EQ(composed(syllable(U"th", U"uơ", U"", 3)), std::string("thuở"));
}

TEST(Syllable, ToneGoesOnLastVowelBeforeFinalConsonant) {
    EXPECT_EQ(composed(syllable(U"t", U"oa", U"n", 1)), std::string("toán"));
    EXPECT_EQ(composed(syllable(U"h", U"o", U"c", 5)), std::string("học"));
}

TEST(Syllable, ToneSkipsIOfGi) {
    EXPECT_EQ(composed(syllable(U"g", U"ia", U"", 2)), std::string("già"));
    EXPECT_EQ(composed(syllable(U"g", U"i", U"", 2)), std::string("gì"));
}

TEST(Syllable, ToneStyleForOaOeUy) {
    EXPECT_EQ(composed(syllable(U"h", U"oa", U"", 1), true), std::string("hoá"));
    EXPECT_EQ(composed(syllable(U"h", U"oa", U"", 1), false), std::string("hóa"));
    EXPECT_EQ(composed(syllable(U"th", U"uy", U"", 3), true), std::string("thuỷ"));
    EXPECT_EQ(composed(syllable(U"th", U"uy", U"", 3), false), std::string("thủy"));
}

TEST(Syllable, StopFinalNeedsSacOrNang) {
    EXPECT_TRUE(syllable(U"h", U"o", U"c", 1).toneOk());  // hóc
    EXPECT_TRUE(syllable(U"h", U"o", U"c", 5).toneOk());  // học
    EXPECT_FALSE(syllable(U"h", U"o", U"c", 2).toneOk()); // Không có "hòc".
    EXPECT_TRUE(syllable(U"h", U"o", U"n", 2).toneOk());  // hòn: không phải phụ âm tắc.
}
