#include <algorithm>
#include <ranges>
#include <string_view>

#include "chars.h"
#include "input_method.h"

namespace engine {
    namespace {
        bool contains(const std::u32string& s, const char32_t c) {
            return s.find(c) != std::u32string::npos;
        }

        bool endsWith(const std::u32string& s, const char32_t c) {
            return !s.empty() && s.back() == c;
        }

        /// Cho phím aa/ee/oo đặt dấu mũ vào chữ cùng loại không đứng cuối vần.
        ///
        /// Chỉ nhận khi kết quả là vần tiếng Việt có dấu mũ, để "hoa" + "o" không thành "hôa".
        /// Ví dụ: "hoi" + "o" -> "hôi" ("hoijo" -> "hội"), "cau" + "a" -> "câu", "kieu" + "e" -> "kiêu".
        ///
        /// @param vowel   Nguyên âm đang gõ.
        /// @param letter  Chữ vừa gõ: 'a', 'e' hoặc 'o'.
        /// @return true nếu đặt dấu mũ được.
        bool circumflexReachesBack(const std::u32string& vowel, const char32_t letter) {
            static constexpr std::u32string_view keyVowels[] = {U"âu", U"ây", U"êu", U"iêu", U"yêu", U"ôi", U"uôi"};
            const size_t pos = vowel.rfind(letter);
            if (pos == std::u32string::npos) {
                return false;
            }
            std::u32string marked = vowel;
            marked[pos] = letter == U'a' ? U'â' : letter == U'e' ? U'ê' : U'ô';
            return std::ranges::contains(keyVowels, std::u32string_view(marked));
        }

        class Telex final : public InputMethodDef {
        public:
            [[nodiscard]] std::u32string keysFor(const std::u32string_view word) const override {
                std::u32string keys;
                int tone = 0;
                char32_t prevBase = 0;
                for (const char32_t c: word) {
                    const char32_t low = toLowerVi(c);
                    const bool upper = low != c;
                    const auto [base, t] = splitTone(low);
                    if (t != 0) {
                        tone = t;
                    }
                    const std::u32string letter = telexOf(base);
                    keys += upper ? toUpperVi(letter[0]) : letter[0];
                    keys.append(letter, 1); // Phím dấu chữ (aa, aw, dd...) giữ chữ thường: "Đ" -> "Dd".
                    if (base == U'o' && prevBase == U'o') {
                        keys += U'o'; // "oo" sẽ thành "ô"; gõ thêm "o" để huỷ: "xooong" -> "xoong".
                    }
                    prevBase = base;
                }
                if (tone != 0) {
                    keys += TONE_KEYS[tone]; // Phím thanh gõ cuối từ: "việt" -> "vieetj".
                }
                return keys;
            }

            [[nodiscard]] std::optional<Transform> match(const Syllable& cur, const char32_t key) const override {
                if (cur.broken()) {
                    return std::nullopt;
                }
                // dd -> đ: phải kiểm tra trước valid(), vì "d" chưa có nguyên âm.
                if (key == U'd') {
                    if (cur.initial == U"đ") {
                        return Transform{.kind = Transform::Kind::CANCEL_MARK, .value = MARK_DSTROKE};
                    }
                    if (cur.initial == U"d" && cur.vowel.empty()) {
                        return Transform{.kind = Transform::Kind::MARK, .value = MARK_DSTROKE};
                    }
                }

                if (!cur.valid()) {
                    return std::nullopt;
                }

                // 1. Thanh điệu: s f r x j. Ví dụ: "as" -> "á".
                if (const int tone = toneOf(key); tone != 0) {
                    if (cur.tone == tone) { // Gõ lặp thì huỷ: "ass" -> "as".
                        return Transform{.kind = Transform::Kind::CANCEL_TONE, .value = tone};
                    }
                    return Transform{.kind = Transform::Kind::TONE, .value = tone};
                }

                // 2. Dấu chữ.
                switch (key) {
                    case U'a': // aa -> â
                        if (contains(cur.vowel, U'â')) {
                            return Transform{.kind = Transform::Kind::CANCEL_MARK, .value = MARK_CIRCUMFLEX};
                        }
                        if (endsWith(cur.vowel, U'a') || circumflexReachesBack(cur.vowel, U'a')) {
                            return Transform{.kind = Transform::Kind::MARK, .value = MARK_CIRCUMFLEX};
                        }
                        break;

                    case U'e': // ee -> ê
                        if (contains(cur.vowel, U'ê')) {
                            return Transform{.kind = Transform::Kind::CANCEL_MARK, .value = MARK_CIRCUMFLEX};
                        }
                        if (endsWith(cur.vowel, U'e') || circumflexReachesBack(cur.vowel, U'e')) {
                            return Transform{.kind = Transform::Kind::MARK, .value = MARK_CIRCUMFLEX};
                        }
                        break;

                    case U'o': // oo -> ô
                        if (contains(cur.vowel, U'ô')) {
                            return Transform{.kind = Transform::Kind::CANCEL_MARK, .value = MARK_CIRCUMFLEX};
                        }
                        if (endsWith(cur.vowel, U'o') || circumflexReachesBack(cur.vowel, U'o')) {
                            return Transform{.kind = Transform::Kind::MARK, .value = MARK_CIRCUMFLEX};
                        }
                        break;

                    case U'w': { // aw -> ă, ow -> ơ, uw -> ư; gõ lặp thì huỷ: "aww" -> "aw".
                        const bool hasHorn =
                                contains(cur.vowel, U'ă') || contains(cur.vowel, U'ơ') || contains(cur.vowel, U'ư');

                        if (hasHorn) {
                            // Ngoại lệ: "ưo" + "w" -> hoàn thiện cặp "ươ". Ví dụ: "dduwowcj" -> "được".
                            for (size_t i = 0; i + 1 < cur.vowel.size(); ++i) {
                                if (cur.vowel[i] == U'ư' && cur.vowel[i + 1] == U'o') {
                                    return Transform{.kind = Transform::Kind::MARK, .value = MARK_HORN};
                                }
                            }
                            // Còn lại: đã có móc mà gõ thêm "w" là huỷ. Ví dụ: "ưa" + "w" -> "uaw".
                            return Transform{.kind = Transform::Kind::CANCEL_MARK, .value = MARK_HORN};
                        }

                        for (const char32_t it: std::views::reverse(cur.vowel)) {
                            if (it == U'a' || it == U'o' || it == U'u') {
                                return Transform{.kind = Transform::Kind::MARK, .value = MARK_HORN};
                            }
                        }
                        break;
                    }

                    case U'd': // dd -> đ: dấu nằm trên phụ âm đầu, không phải nguyên âm.
                        if (cur.initial == U"đ") {
                            return Transform{.kind = Transform::Kind::CANCEL_MARK, .value = MARK_DSTROKE};
                        }
                        if (cur.initial == U"d") {
                            return Transform{.kind = Transform::Kind::MARK, .value = MARK_DSTROKE};
                        }
                        break;

                    default:
                        break;
                }
                return std::nullopt; // Phím thường: nối thêm vào âm tiết.
            }

        private:
            static constexpr char32_t TONE_KEYS[] = U" sfrxj";

            static std::u32string telexOf(const char32_t base) {
                switch (base) {
                    case U'ă':
                        return U"aw";
                    case U'â':
                        return U"aa";
                    case U'ê':
                        return U"ee";
                    case U'ô':
                        return U"oo";
                    case U'ơ':
                        return U"ow";
                    case U'ư':
                        return U"uw";
                    case U'đ':
                        return U"dd";
                    default:
                        return {base};
                }
            }

            static int toneOf(const char32_t key) {
                switch (key) {
                    case U's':
                        return 1; // Sắc.
                    case U'f':
                        return 2; // Huyền.
                    case U'r':
                        return 3; // Hỏi.
                    case U'x':
                        return 4; // Ngã.
                    case U'j':
                        return 5; // Nặng.
                    default:
                        return 0;
                }
            }
        };
    } // namespace

    std::unique_ptr<InputMethodDef> makeTelex() {
        return std::make_unique<Telex>();
    }
} // namespace engine
