#pragma once
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "syllable.h"

namespace engine {
    struct Transform {
        enum class Kind { TONE, MARK, CANCEL_TONE, CANCEL_MARK, NONE };
        Kind kind = Kind::NONE;
        int value = 0;
    };

    inline constexpr int MARK_CIRCUMFLEX = 1; // â ê ô  (aa/ee/oo)
    inline constexpr int MARK_HORN = 2; // ă ơ ư  (aw/ow/uw)
    inline constexpr int MARK_DSTROKE = 3; // đ      (dd)

    class InputMethodDef {
    public:
        virtual ~InputMethodDef() = default;

        [[nodiscard]] virtual std::optional<Transform> match(const Syllable& current, char32_t key) const = 0;

        [[nodiscard]] virtual const char* name() const = 0;

        // Chuoi phim go ra `word` (dung de nap lai tu da co san trong app): "Việt" -> "Vieetj".
        [[nodiscard]] virtual std::u32string keysFor(std::u32string_view word) const = 0;
    };

    std::unique_ptr<InputMethodDef> makeTelex();
} // namespace engine
