#include "direct_output.h"

#include <algorithm>
#include <optional>

#include "chars.h"
#include "syllable.h"

namespace engine {
    namespace {
        /// App tự làm gì với phím này nếu bộ gõ trả phím lại.
        ///
        /// Ví dụ: 'a' -> chèn "a"; Space -> chèn " "; Backspace -> xoá 1; Enter, Ctrl+S -> không biết chắc.
        ///
        /// @param key  Phím gốc.
        /// @return Việc app tự làm; nullopt nếu không biết chắc.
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

        /// Để app nhận phím gốc nếu Edit trùng hẳn với việc app tự làm.
        ///
        /// Ví dụ: gõ "v" -> Edit {chèn "v"} trùng với app tự làm -> trả Edit rỗng, app nhận "v".
        ///
        /// @param edit  Việc sửa chữ bộ gõ định làm.
        /// @param key   Phím gốc.
        /// @return Edit rỗng nếu app tự làm là đủ; ngược lại trả `edit`.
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
                    appHandles(key); // Enter, Tab, Backspace... đi tiếp vào app sau chữ vừa chốt.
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
        tail_.clear(); // Enter, mũi tên, phím tắt...: không biết chắc chữ trước con trỏ nữa.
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
        /// Có phải chữ cái Latin hoặc chữ tiếng Việt (bỏ thanh rồi là a-z hoặc ă â ê ô ơ ư đ).
        ///
        /// Ví dụ: 'a', 'Ệ', 'đ' -> true; '1', ' ', '.' -> false.
        ///
        /// @param c  Ký tự cần xét.
        /// @return true nếu là chữ của một từ.
        bool isWordLetter(const char32_t c) {
            const char32_t base = splitTone(toLowerVi(c)).first;
            return (base >= U'a' && base <= U'z') || std::u32string_view(U"ăâêôơưđ").contains(base);
        }

        /// Lấy từ nằm sát ngay trước con trỏ.
        ///
        /// Ví dụ: "xin chào viê" -> "viê"; "xin chào " -> rỗng; một chuỗi 11 chữ cái liền -> rỗng (quá dài).
        ///
        /// @param textBeforeCursor  Chữ trước con trỏ.
        /// @return Từ cuối; rỗng nếu không có hoặc dài quá 10 ký tự.
        std::u32string_view lastWord(const std::u32string_view textBeforeCursor) {
            constexpr size_t maxLength = 10; // Từ tiếng Việt dài nhất khoảng 7 ký tự ("nghiêng").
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
        // Surrounding text phải khớp đoạn chữ bộ gõ biết chắc, và từ cần nạp nằm trọn trong đoạn đó.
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
