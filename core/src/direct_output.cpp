#include "direct_output.h"

#include <algorithm>
#include <optional>

#include "chars.h"
#include "syllable.h"

namespace engine {
    namespace {
        // App tự làm gì với phím này nếu bộ gõ trả phím lại? Không biết chắc thì nullopt.
        std::optional<Edit> naturalEdit(const KeyInput& key) {
            if (key.ctrlOrAlt) {
                return std::nullopt;
            }
            switch (key.special) {
                case KeyInput::Special::SPACE:
                    return Edit{.insert = " "};
                case KeyInput::Special::BACKSPACE:
                    return Edit{.backspaces = 1, .insert = ""};
                case KeyInput::Special::NONE:
                    if (key.ch != 0) {
                        return Edit{.insert = toUtf8(std::u32string(1, key.ch))};
                    }
                    return std::nullopt;
                default:
                    return std::nullopt;
            }
        }

        // Edit trùng hẳn với việc app tự làm -> để app nhận phím gốc, không sửa chữ.
        Edit preferNaturalKey(Edit edit, const KeyInput& key) {
            if (const auto natural = naturalEdit(key);
                natural && natural->backspaces == edit.backspaces && natural->insert == edit.insert) {
                return {};
            }
            return edit;
        }
    } // namespace

    Edit diffText(const std::u32string_view shown, const std::u32string_view wanted) {
        const auto [shownIt, wantedIt] = std::ranges::mismatch(shown, wanted);
        return {
                .backspaces = static_cast<int>(shown.end() - shownIt),
                .insert = toUtf8(std::u32string_view(wantedIt, wanted.end())),
        };
    }

    Edit DirectOutput::apply(const Result& result, const KeyInput& key) {
        switch (result.action) {
            case Action::PASS_THROUGH:
                shown_.clear();
                appHandles(key);
                return {};

            case Action::UPDATE_PREEDIT: {
                std::u32string wanted = fromUtf8(result.text);
                Edit edit = diffText(shown_, wanted);
                edit.consumeKey = true;
                shown_ = std::move(wanted);
                tail_ = shown_;
                return preferNaturalKey(std::move(edit), key);
            }

            case Action::COMMIT: {
                std::u32string committed = fromUtf8(result.text);
                Edit edit = diffText(shown_, committed);
                edit.consumeKey = !result.forwardKey;
                shown_.clear();
                tail_ = std::move(committed);
                if (!edit.consumeKey) {
                    appHandles(key); // Enter/Tab/Backspace... di tiep vao app sau chu vua chot
                    return edit;
                }
                return preferNaturalKey(std::move(edit), key);
            }
        }
        return {};
    }

    void DirectOutput::appHandles(const KeyInput& key) {
        if (key.special == KeyInput::Special::BACKSPACE && !key.ctrlOrAlt) {
            if (!tail_.empty()) {
                tail_.pop_back();
            }
            return;
        }
        tail_.clear(); // Enter, mui ten, phim tat...: khong biet chac chu truoc con tro nua
    }

    void DirectOutput::reset() {
        shown_.clear();
        tail_.clear();
    }

    void DirectOutput::forgetWord() {
        shown_.clear();
    }

    void DirectOutput::restore(const std::u32string_view word) {
        shown_ = word;
        tail_ = word;
    }

    namespace {
        // Chu cai Latin hoac chu tieng Viet (bo thanh roi la a-z hoac ă â ê ô ơ ư đ).
        bool isWordLetter(const char32_t c) {
            const char32_t base = splitTone(toLowerVi(c)).first;
            return (base >= U'a' && base <= U'z') || std::u32string_view(U"ăâêôơưđ").contains(base);
        }

        // Tu (chu cai Latin/tieng Viet) nam sat ngay truoc con tro; rong neu khong co hoac qua dai.
        std::u32string_view lastWord(const std::u32string_view textBeforeCursor) {
            constexpr size_t maxLength = 10; // tu tieng Viet dai nhat ~7 ky tu ("nghiêng")
            size_t start = textBeforeCursor.size();
            while (start > 0 && isWordLetter(textBeforeCursor[start - 1])) {
                --start;
            }
            const std::u32string_view word = textBeforeCursor.substr(start);
            return word.size() <= maxLength ? word : std::u32string_view{};
        }
    } // namespace

    bool resumeWord(InputProcessor& processor, DirectOutput& output, const std::u32string_view textBeforeCursor) {
        if (!processor.empty()) {
            return false;
        }
        // Surrounding text phai khop doan chu bo go biet chac, va tu can nap nam tron trong doan do.
        const std::u32string& tail = output.knownTail();
        if (tail.empty() || !textBeforeCursor.ends_with(tail)) {
            return false;
        }
        const std::u32string_view word = lastWord(textBeforeCursor);
        if (word.empty() || word.size() > tail.size() || !processor.restore(word)) {
            return false;
        }
        output.restore(word);
        return true;
    }
} // namespace engine
