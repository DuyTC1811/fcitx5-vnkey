#include "syllable.h"

#include <cassert>

#include "chars.h"

namespace engine {
    namespace {
        // BẢN NFC: NGUYÊN ÂM GỐC  x THANH ĐIỆU -> KÝ TỰ XOẠN SẴN
        constexpr std::u32string_view BASES = U"aăâeêioôơuưy";
        constexpr char32_t TONE_TABLE[12][6] = {
                {U'a', U'á', U'à', U'ả', U'ã', U'ạ'}, {U'ă', U'ắ', U'ằ', U'ẳ', U'ẵ', U'ặ'},
                {U'â', U'ấ', U'ầ', U'ẩ', U'ẫ', U'ậ'}, {U'e', U'é', U'è', U'ẻ', U'ẽ', U'ẹ'},
                {U'ê', U'ế', U'ề', U'ể', U'ễ', U'ệ'}, {U'i', U'í', U'ì', U'ỉ', U'ĩ', U'ị'},
                {U'o', U'ó', U'ò', U'ỏ', U'õ', U'ọ'}, {U'ô', U'ố', U'ồ', U'ổ', U'ỗ', U'ộ'},
                {U'ơ', U'ớ', U'ờ', U'ở', U'ỡ', U'ợ'}, {U'u', U'ú', U'ù', U'ủ', U'ũ', U'ụ'},
                {U'ư', U'ứ', U'ừ', U'ử', U'ữ', U'ự'}, {U'y', U'ý', U'ỳ', U'ỷ', U'ỹ', U'ỵ'},
        };

        char32_t withTone(const char32_t base, const int tone) {
            assert(tone >= 1 && tone <= 5);
            const auto pos = BASES.find(base);
            if (pos == std::u32string_view::npos) {
                return base;
            }
            return TONE_TABLE[pos][tone];
        }

        bool isMarkedVowel(const char32_t c) {
            return c == U'ă' || c == U'â' || c == U'ê' || c == U'ô' || c == U'ơ' || c == U'ư';
        }

        constexpr bool isStopCoda(const std::u32string_view c) noexcept {
            switch (c.size()) {
                case 1:
                    return c[0] == U'p' || c[0] == U't' || c[0] == U'c';
                case 2:
                    return c[0] == U'c' && c[1] == U'h';
                default:
                    return false;
            }
        }

        constexpr bool isValidCoda(const std::u32string_view c) noexcept {
            switch (c.size()) {
                case 0:
                    return true; // coda rỗng hợp lệ
                case 1:
                    return c[0] == U'c' || c[0] == U'm' || c[0] == U'n' || c[0] == U'p' || c[0] == U't';
                case 2:
                    return (c[0] == U'c' && c[1] == U'h') // ch
                           || (c[0] == U'n' && (c[1] == U'g' || c[1] == U'h')); // ng, nh
                default:
                    return false;
            }
        }
        // Phu am dau tieng Viet ("gi", "qu" tinh la phu am dau; rong = tu bat dau bang nguyen am).
        constexpr std::u32string_view INITIALS[] = {
                U"",   U"b",  U"c",  U"ch", U"d",  U"đ",  U"g",  U"gh", U"gi", U"h", U"k",  U"kh", U"l",  U"m",  U"n",
                U"ng", U"ngh", U"nh", U"p", U"ph", U"q",  U"qu", U"r",  U"s",  U"t", U"th", U"tr", U"v",  U"x",
        };

        // Phan nguyen am (bo thanh) cua cac van tieng Viet.
        constexpr std::u32string_view NUCLEI[] = {
                U"a",  U"ă",  U"â",  U"e",  U"ê",  U"i",  U"o",  U"ô",  U"ơ",  U"u",  U"ư",  U"y",                // don
                U"ai", U"ao", U"au", U"ay", U"âu", U"ây", U"eo", U"êu", U"ia", U"iê", U"iu", U"oa", U"oă", U"oe", // doi
                U"oi", U"oo", U"ôi", U"ơi", U"ua", U"uâ", U"uê", U"ui", U"uô", U"uơ", U"uy", U"ưa", U"ưi", U"ưu",
                U"ươ", U"yê",
                U"iêu", U"yêu", U"oai", U"oay", U"oao", U"oeo", U"uây", U"uôi", U"ươi", U"ươu", U"uya", U"uyê", // ba
                U"uyu",
        };

        template <size_t N>
        bool isOneOf(const std::u32string_view (&list)[N], const std::u32string_view s) {
            for (const auto item: list) {
                if (item == s) {
                    return true;
                }
            }
            return false;
        }
    } // namespace

    std::pair<char32_t, int> splitTone(const char32_t lower) {
        for (const auto& row: TONE_TABLE) {
            for (int tone = 1; tone <= 5; ++tone) {
                if (row[tone] == lower) {
                    return {row[0], tone};
                }
            }
        }
        return {lower, 0};
    }

    void Syllable::pushInitial(const char32_t c, const bool upper) {
        initial += c;
        upInitial.push_back(upper);
    }

    void Syllable::pushVowel(const char32_t c, const bool upper) {
        vowel += c;
        upVowel.push_back(upper);
    }

    void Syllable::pushCoda(const char32_t c, const bool upper) {
        coda += c;
        upCoda.push_back(upper);
    }

    bool Syllable::broken() const {
        return coda.find_first_of(U"aeiouy") != std::u32string::npos;
    }

    bool Syllable::valid() const {
        return !vowel.empty();
    }

    std::u32string Syllable::compose(const bool newToneStyle) const {
        std::u32string v = vowel;
        if (tone >= 1 && tone <= 5 && !v.empty()) {
            if (const int pos = tonePosition(newToneStyle); pos >= 0) {
                v[pos] = withTone(v[pos], tone);
            }
        }

        std::u32string out = initial + v + coda;
        // Ap case dung MOT cho duy nhat. Moi transform deu bao toan do dai
        // (d->đ, uo->ươ, a->á) nen cac co luon thang hang voi out.
        size_t i = 0;
        const auto applyFlags = [&](const std::vector<bool>& flags) {
            for (const bool up: flags) {
                if (up) {
                    out[i] = toUpperVi(out[i]);
                }
                ++i;
            }
        };
        applyFlags(upInitial);
        applyFlags(upVowel);
        applyFlags(upCoda);
        return out;
    }

    int Syllable::tonePosition(const bool newToneStyle) const {
        if (vowel.empty()) {
            return -1;
        }

        // Quy tac 1: co nguyen am mang dau chu (â ê ô ơ ư ă) -> dau thanh dat vao no
        // Lay cai CUOI (uong -> dau tren ơ: "ươ")
        for (int i = static_cast<int>(vowel.size()) - 1; i >= 0; --i) {
            if (isMarkedVowel(vowel[i])) {
                return i;
            }
        }

        int start = 0;
        if (initial == U"g" && vowel.size() >= 2 && vowel[0] == U'i') {
            start = 1;
        }
        const int n = static_cast<int>(vowel.size()) - start;

        // Quy tac 2: co phu am cuoi -> dau tren nguyen am cuoi ("toán", "học")
        if (!coda.empty()) {
            return static_cast<int>(vowel.size()) - 1;
        }

        if (n == 1) {
            return start;
        }
        if (n == 3) {
            return start + 1;
        }
        // 2 nguyen am: oa/oe/uy kieu moi -> dau cuoi ("hoá"); kieu cu -> dau dau ("hóa")
        const auto eff = std::u32string_view(vowel).substr(start);
        if (eff == U"oa" || eff == U"oe" || eff == U"uy") {
            return newToneStyle ? start + 1 : start;
        }
        return start;
    }

    bool Syllable::structureOk() const {
        // Coda hop le: rong, c, ch, m, n, ng, nh, p, t
        // (i/y/o/u cuoi da duoc phan vao vowel roi)
        return isValidCoda(coda);
    }

    bool Syllable::toneOk() const {
        return !isStopCoda(coda) || tone == 1 || tone == 5; // SẮC HOẶC NẶNG
    }

    bool Syllable::initialOk() const {
        return isOneOf(INITIALS, initial);
    }

    bool Syllable::isVietnamese() const {
        std::u32string_view nucleus = vowel;
        if (initial == U"g" && nucleus.size() >= 2 && nucleus[0] == U'i') {
            nucleus.remove_prefix(1); // "gi" la phu am dau: "giữa" -> van "ưa"
        }
        return initialOk() && isOneOf(NUCLEI, nucleus) && isValidCoda(coda);
    }

} // namespace engine
