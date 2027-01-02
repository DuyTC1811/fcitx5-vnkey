#include "telexkey.h"
#include "keymap.h"

#include <optional>
#include <string>
#include <string_view>

#include <fcitx-utils/key.h>
#include <fcitx/inputcontext.h>
#include <fcitx/surroundingtext.h>

#include "utils/client_route.h"
#include "utils/log.h"

using namespace fcitx;
using telexkey::describeSurrounding;

namespace {
    // Phím Backspace giả phải có keycode thật: trên GNOME Wayland (frontend IBus) và
    // virtual-keyboard, app nhận phím theo keycode chứ không theo keysym. Keycode 0 thì app
    // nhận phím rỗng, không xoá gì, còn chữ mới vẫn được commit nên bị thừa chữ.
    // Ví dụ: "booj" ra "bôộ" thay vì "bộ".
    // 22 = X keycode của BackSpace (evdev KEY_BACKSPACE 14 + 8), không đổi theo layout.
    constexpr int kBackSpaceKeycode = 22;

    /// App có hiểu lệnh xoá chữ trực tiếp (deleteSurroundingText) không.
    ///
    /// App gửi surrounding text (ô nhập GTK/Qt, trình duyệt...) thì hiểu; terminal và app cũ thì
    /// không, phải dùng Backspace giả.
    /// Ví dụ: ô nhập của gedit -> true; gnome-terminal -> false.
    ///
    /// @param ic  Input context của app.
    /// @return true nếu xoá trực tiếp được.
    bool canDeleteSurrounding(const InputContext* ic) {
        return ic->capabilityFlags().test(CapabilityFlag::SurroundingText) && ic->surroundingText().isValid();
    }

    /// Trước khi gõ một chữ cái, nạp lại từ ngay trước con trỏ (sau Backspace, click chuột...)
    /// để vẫn thêm dấu được. Chỉ chạy với chữ cái a-z, không chạy với dấu câu hay số.
    ///
    /// Ví dụ: app có "viê|", gõ "tj" -> nạp lại "viê" rồi thành "việt".
    ///
    /// @param ic     Input context của app.
    /// @param state  Trạng thái gõ của input context.
    /// @param key    Phím sắp gõ.
    void resumeWordBeforeCursor(InputContext* ic, TelexKeyState& state, const engine::KeyInput& key) {
        const bool latinLetter = (key.ch >= U'a' && key.ch <= U'z') || (key.ch >= U'A' && key.ch <= U'Z');
        if (!latinLetter || key.ctrlOrAlt || !state.processor_.empty() || !canDeleteSurrounding(ic)) {
            return;
        }
        const SurroundingText& st = ic->surroundingText();
        if (st.cursor() != st.anchor()) {
            TELEXKEY_DEBUG() << "   ↳ NẠP-LẠI  BỎ-QUA = ĐANG-CHỌN-CHỮ";
            return; // Đang chọn chữ: gõ sẽ thay thế vùng chọn.
        }
        const std::u32string text = engine::fromUtf8(st.text());
        if (st.cursor() > text.size()) {
            TELEXKEY_WARN() << "   ↳ NẠP-LẠI  LỖI = CON-TRỎ-NGOÀI-ĐOẠN-CHỮ  CON-TRỎ = " << st.cursor()
                            << "  ĐỘ-DÀI = " << text.size();
            return;
        }
        const bool resumed =
                engine::resumeWord(state.processor_, state.output_, std::u32string_view(text).substr(0, st.cursor()));
        TELEXKEY_DEBUG() << "   ↳ NẠP-LẠI  KẾT-QUẢ = " << telexkey::yesNo(resumed) << "  ĐANG-HIỆN = \""
                         << engine::toUtf8(state.output_.shown()) << "\"  " << describeSurrounding(ic);
    }

    /// Frontend đã tự chặn sự kiện trong lúc xử lý phím chưa.
    ///
    /// Frontend xim và module GTK3 của Fcitx5 (frontend dbus + KeyEventOrderFix) đã tự chặn.
    /// Chặn thêm lần nữa trên cùng IC thì Fcitx5 ném invalid_argument
    /// ("setBlockEventToClient has invalid argument") và abort cả tiến trình: mọi app mất bàn phím.
    /// Ví dụ: app GTK3 -> true; app Qt -> false.
    ///
    /// @param ic  Input context của app.
    /// @return true nếu không được chặn thêm.
    bool frontendBlocksEvents(const InputContext* ic) {
        const telexkey::ClientRoute route = telexkey::detectClientRoute(ic);
        return route == telexkey::ClientRoute::XIM || route == telexkey::ClientRoute::GTK3_MODULE;
    }

    /// Cách sửa chữ trong app.
    enum class EditMethod {
        INSERT_ONLY,      // Không cần xoá, chỉ commit chữ mới.
        SURROUNDING_TEXT, // App tự xoá theo lệnh deleteSurroundingText, rồi commit.
        DEL_IN_COMMIT,    // Terminal: ký tự DEL (0x7F) nằm ngay đầu chuỗi commit.
        FAKE_BACKSPACE,   // Backspace giả, rồi commit.
        FAKE_KEYS,        // Backspace giả và chữ mới đều là phím giả, không commit.
    };

    /// Chữ trước con trỏ mà app báo có đúng là chữ bộ gõ nghĩ đang hiện không.
    ///
    /// Ví dụ: bộ gõ nghĩ đang hiện "bô", app báo "xin bô|" -> true; app báo "bô\n|" -> false.
    ///
    /// @param ic    Input context của app.
    /// @param word  Chữ bộ gõ nghĩ đang hiện.
    /// @return true nếu chữ trước con trỏ kết thúc bằng `word`.
    bool surroundingEndsWith(const InputContext* ic, const std::u32string_view word) {
        if (!canDeleteSurrounding(ic)) {
            return false;
        }
        const SurroundingText& st = ic->surroundingText();
        const std::u32string text = engine::fromUtf8(st.text());
        if (st.cursor() != st.anchor() || st.cursor() > text.size()) {
            return false;
        }
        return std::u32string_view(text).substr(0, st.cursor()).ends_with(word);
    }

    /// Chọn cách sửa chữ theo đường app nối với Fcitx5 (telexkey::detectClientRoute), không theo
    /// tên từng app.
    ///
    /// Ví dụ: app GTK3 -> FAKE_KEYS; terminal GTK4 (không có surrounding text) -> DEL_IN_COMMIT;
    /// ô nhập có surrounding text khớp -> SURROUNDING_TEXT.
    ///
    /// @param ic           Input context của app.
    /// @param edit         Việc sửa chữ cần làm.
    /// @param shownBefore  Chữ bộ gõ đã đưa vào app trước lần sửa này (DirectOutput::shown()).
    /// @return Cách sửa chữ.
    EditMethod chooseEditMethod(const InputContext* ic, const engine::Edit& edit,
                                const std::u32string_view shownBefore) {
        if (ic->capabilityFlags().test(CapabilityFlag::SurroundingText)) {
            if (edit.backspaces == 0) {
                return EditMethod::INSERT_ONLY;
            }
            if (surroundingEndsWith(ic, shownBefore)) {
                return EditMethod::SURROUNDING_TEXT;
            }
            // Surrounding text không khớp chữ bộ gõ đã viết: xoá trực tiếp sẽ xoá nhầm. Ví dụ:
            // Telegram Web (contenteditable trong Firefox) sau một lần sửa báo "bô\n" trước con
            // trỏ thay vì "bô": xoá 1 ký tự xoá mất "\n" chứ không xoá "ô", nên "booj" ra "bôộ".
            // Phím giả đi qua bộ soạn thảo của app nên xoá đúng ký tự người dùng thấy.
            TELEXKEY_DEBUG() << "   ↳ SỬA      SURROUNDING-LỆCH = CÓ  BỘ-GÕ-NGHĨ = \"" << engine::toUtf8(shownBefore)
                             << "\"  " << describeSurrounding(ic);
        }
        switch (telexkey::detectClientRoute(ic)) {
            case telexkey::ClientRoute::GTK3_MODULE:
                // Phím giả xếp hàng GDK nhưng commit đi ngay, nên gửi cả chữ mới bằng phím giả,
                // kể cả khi chỉ chèn: commit chen ngang sẽ vượt lên trước phím giả đang chờ.
                return EditMethod::FAKE_KEYS;
            case telexkey::ClientRoute::GTK4_MODULE:
                if (edit.backspaces == 0) {
                    return EditMethod::INSERT_ONLY;
                }
                if (ic->capabilityFlags().test(CapabilityFlag::SurroundingText)) {
                    // Ô nhập chữ GTK4 báo surrounding lệch: module GTK4 bỏ qua phím giả, DEL thì
                    // hiện thành ký tự rác, nên vẫn xoá trực tiếp là ít sai nhất.
                    return canDeleteSurrounding(ic) ? EditMethod::SURROUNDING_TEXT : EditMethod::FAKE_BACKSPACE;
                }
                // Đến đây là app GTK4 không có surrounding text. Ô nhập chữ GTK4 (GtkText, GtkTextView)
                // luôn trả lời retrieve-surrounding nên có SurroundingText; chỉ widget terminal (VTE,
                // Ghostty...) thì không, nên coi là terminal dù tên app là gì (org.gnome.Console,
                // Ptyxis, Velocitty của Linux Mint...). Module GTK4 bỏ qua phím giả nên chỉ còn cách
                // đưa ký tự DEL vào chuỗi commit: shell hiểu DEL là xoá một ký tự.
                return EditMethod::DEL_IN_COMMIT;
            default:
                return edit.backspaces == 0 ? EditMethod::INSERT_ONLY : EditMethod::FAKE_BACKSPACE;
        }
    }

    const char* editMethodName(const EditMethod method) {
        switch (method) {
            case EditMethod::INSERT_ONLY:
                return "CHỈ-CHÈN";
            case EditMethod::SURROUNDING_TEXT:
                return "XOÁ-TRỰC-TIẾP";
            case EditMethod::DEL_IN_COMMIT:
                return "DEL-TRONG-CHỮ";
            case EditMethod::FAKE_BACKSPACE:
                return "BACKSPACE-GIẢ";
            case EditMethod::FAKE_KEYS:
                return "TOÀN-PHÍM-GIẢ";
        }
        return "?";
    }

    void sendFakeKey(InputContext* ic, const Key& key) {
        ic->forwardKey(key, false);
        ic->forwardKey(key, true);
    }

    void sendFakeBackspaces(InputContext* ic, const int count) {
        const Key backspace(FcitxKey_BackSpace, KeyStates(), kBackSpaceKeycode);
        for (int i = 0; i < count; ++i) {
            sendFakeKey(ic, backspace);
        }
    }

    /// Gửi chữ bằng phím giả: mỗi ký tự thành một phím theo keysym Unicode.
    ///
    /// Ví dụ: "ộn" -> phím 0x1001ed9 ("ộ") rồi phím 'n'.
    ///
    /// @param ic    Input context của app.
    /// @param text  Chữ cần gửi, mã hoá UTF-8.
    void sendTextAsFakeKeys(InputContext* ic, const std::string& text) {
        for (const char32_t ch: engine::fromUtf8(text)) {
            sendFakeKey(ic, Key(Key::keySymFromUnicode(ch)));
        }
    }

    /// Sửa chữ trong app theo kiểu gõ thẳng: không preedit, chữ nằm thật trong app (không gạch chân).
    ///
    /// Xoá phần cũ rồi chèn phần mới theo cách chooseEditMethod() chọn. InputContextEventBlocker
    /// gom các sự kiện lại và gửi cho app theo đúng thứ tự (trừ khi frontend đã tự chặn).
    /// Ví dụ: app có "viet", edit {backspaces = 2, insert = "ệt"} -> app còn "vi" rồi thành "việt".
    ///
    /// @param ic           Input context của app.
    /// @param edit         Việc sửa chữ cần làm.
    /// @param shownBefore  Chữ bộ gõ đã đưa vào app trước lần sửa này.
    void applyEdit(InputContext* ic, const engine::Edit& edit, const std::u32string_view shownBefore) {
        if (edit.empty()) {
            return;
        }
        const EditMethod method = chooseEditMethod(ic, edit, shownBefore);
        TELEXKEY_DEBUG() << "   ↳ SỬA      XOÁ = " << edit.backspaces << "  CHÈN = \"" << edit.insert
                         << "\"  CÁCH = " << editMethodName(method) << "  " << describeSurrounding(ic);
        // Blocker phải sống tới cuối hàm để gom cả phần xoá lẫn phần chèn.
        // Ví dụ: Backspace giả và commit "ệt" tới app theo đúng thứ tự, không bị phím khác chen vào.
        std::optional<InputContextEventBlocker> blocker;
        if (!frontendBlocksEvents(ic)) {
            blocker.emplace(ic);
        }

        std::string text = edit.insert;
        switch (method) {
            case EditMethod::INSERT_ONLY:
                break;
            case EditMethod::SURROUNDING_TEXT:
                ic->deleteSurroundingText(-edit.backspaces, static_cast<unsigned int>(edit.backspaces));
                break;
            case EditMethod::DEL_IN_COMMIT:
                // Một chuỗi duy nhất, ví dụ "\x7f\x7f\x7fộng": terminal ghi thẳng vào PTY
                // theo đúng thứ tự, shell xoá 3 ký tự rồi chèn "ộng".
                text.insert(0, static_cast<size_t>(edit.backspaces), '\x7f');
                break;
            case EditMethod::FAKE_BACKSPACE:
                sendFakeBackspaces(ic, edit.backspaces);
                break;
            case EditMethod::FAKE_KEYS:
                sendFakeBackspaces(ic, edit.backspaces);
                sendTextAsFakeKeys(ic, text);
                text.clear();
                break;
        }
        if (!text.empty()) {
            ic->commitString(text);
        }
    }
} // namespace

TelexKeyEngine::TelexKeyEngine(Instance* instance) : factory_([](InputContext&) { return new TelexKeyState(); }) {
    instance->inputContextManager().registerProperty("telexkeyState", &factory_);
    TELEXKEY_INFO() << "[KHỞI-ĐỘNG] ĐÃ-NẠP = TELEXKEY  KIỂU-GÕ = TELEX  HIỂN-THỊ = GÕ-THẲNG";
}

void TelexKeyEngine::activate(const InputMethodEntry&, InputContextEvent& event) {
    TELEXKEY_DEBUG() << "[KÍCH-HOẠT] " << telexkey::describeInputContext(event.inputContext());
    event.inputContext()->propertyFor(&factory_)->reset();
}

// Chữ đang gõ đã nằm sẵn trong app, nên ở đây chỉ dọn trạng thái của bộ gõ, không sửa chữ.
// Nhờ vậy phím sau không xoá nhầm chỗ khác.
// Ví dụ: gõ "viê" rồi click sang ô khác -> ô cũ giữ "viê", ô mới bắt đầu từ mới.
void TelexKeyEngine::reset(const InputMethodEntry&, InputContextEvent& event) {
    auto* state = event.inputContext()->propertyFor(&factory_);
    TELEXKEY_DEBUG() << "[ĐẶT-LẠI] SỰ-KIỆN = " << telexkey::eventName(event.type()) << "  ĐANG-HIỆN = \""
                     << engine::toUtf8(state->output_.shown()) << "\"";

    // App tự yêu cầu reset: chỉ quên từ, để phím sau còn nạp lại được.
    // Firefox (module GTK của Fcitx5) gọi reset sau mọi phím nó tự xử lý;
    // nếu xoá sạch ở đây thì "coongj" ra nguyên "coongj" thay vì "cộng".
    if (event.type() == EventType::InputContextReset) {
        state->forgetWord();
        return;
    }

    // Mất focus hoặc đổi bộ gõ: từ cũ không còn liên quan, xoá sạch.
    state->reset();
}

void TelexKeyEngine::keyEvent(const InputMethodEntry&, KeyEvent& keyEvent) {
    if (keyEvent.isRelease()) {
        return;
    }

    // Nhấn riêng Shift/Ctrl/Alt/Super/CapsLock: không làm gì, giữ nguyên từ đang gõ.
    // Ví dụ: gõ "D", nhả Shift, nhấn lại Shift rồi gõ tiếp "oongf" vẫn ra "Đồng".
    if (keyEvent.key().isModifier()) {
        return;
    }

    auto* ic = keyEvent.inputContext();
    auto* state = ic->propertyFor(&factory_);

    // Log theo nhóm: dòng [PHÍM] rồi các dòng "↳" là những gì xảy ra với phím đó.
    TELEXKEY_DEBUG() << "[PHÍM] " << keyEvent.key().toString();

    // Ranh giới addon -> core: đổi phím Fcitx5 sang kiểu thuần của core.
    const engine::KeyInput key = toKeyInput(keyEvent.key());
    resumeWordBeforeCursor(ic, *state, key);
    const engine::Result result = state->processor_.process(key);
    const std::u32string shownBefore = state->output_.shown();
    const engine::Edit edit = state->output_.apply(result, key);
    TELEXKEY_DEBUG() << "   ↳ XỬ-LÝ    " << telexkey::actionName(result.action) << "  CHỮ = \"" << result.text
                     << "\"  NUỐT-PHÍM = " << telexkey::yesNo(edit.consumeKey);

    applyEdit(ic, edit, shownBefore);
    if (edit.consumeKey) {
        keyEvent.filterAndAccept();
    }
    // Không filterAndAccept thì app nhận phím gốc (chữ thường, Space, Enter/Tab/Ctrl+..., phím không xử lý).
}

FCITX_ADDON_FACTORY(TelexKeyEngineFactory);
