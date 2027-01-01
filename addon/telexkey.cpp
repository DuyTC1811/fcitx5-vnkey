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
    // Phim Backspace gia PHAI co keycode that: tren GNOME Wayland (frontend IBus) va
    // virtual-keyboard, app nhan phim theo keycode chu khong theo keysym. Keycode 0
    // -> app nhan phim rong, khong xoa gi, con chu moi van duoc commit -> chu bi du.
    // 22 = X keycode cua BackSpace (evdev KEY_BACKSPACE 14 + 8), khong doi theo layout.
    constexpr int kBackSpaceKeycode = 22;

    // App co gui surrounding text (o nhap GTK/Qt, trinh duyet...) thi hieu duoc lenh
    // xoa chu truc tiep. Terminal va app cu thi khong -> phai dung Backspace gia.
    bool canDeleteSurrounding(const InputContext* ic) {
        return ic->capabilityFlags().test(CapabilityFlag::SurroundingText) && ic->surroundingText().isValid();
    }

    // Truoc khi go mot chu cai: nap lai tu ngay truoc con tro (sau Backspace, click chuot...)
    // de van them dau duoc ("viê|" + "tj" -> "việt"). Chi chu cai a-z, khong dau cau/so.
    void resumeWordBeforeCursor(InputContext* ic, TelexKeyState& state, const engine::KeyInput& key) {
        const bool latinLetter = (key.ch >= U'a' && key.ch <= U'z') || (key.ch >= U'A' && key.ch <= U'Z');
        if (!latinLetter || key.ctrlOrAlt || !state.processor_.empty() || !canDeleteSurrounding(ic)) {
            return;
        }
        const SurroundingText& st = ic->surroundingText();
        if (st.cursor() != st.anchor()) {
            TELEXKEY_DEBUG() << "   ↳ NẠP-LẠI  BỎ-QUA = ĐANG-CHỌN-CHỮ";
            return; // dang chon chu: go se thay the vung chon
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

    // Frontend xim, va module GTK3 cua Fcitx5 (frontend dbus + KeyEventOrderFix), da tu chan su
    // kien trong luc xu ly phim. Chan them lan nua tren cung IC thi Fcitx5 nem invalid_argument
    // ("setBlockEventToClient has invalid argument") va abort ca tien trinh: moi app mat ban phim.
    bool frontendBlocksEvents(const InputContext* ic) {
        const telexkey::ClientRoute route = telexkey::detectClientRoute(ic);
        return route == telexkey::ClientRoute::XIM || route == telexkey::ClientRoute::GTK3_MODULE;
    }

    enum class EditMethod {
        INSERT_ONLY,      // KHÔNG CẦN XOÁ, CHỈ COMMIT CHỮ MỚI
        SURROUNDING_TEXT, // APP TỰ XOÁ THEO LỆNH deleteSurroundingText, RỒI COMMIT
        DEL_IN_COMMIT,    // terminal: KÝ TỰ DEL (0x7F) NẰM NGAY ĐẦU CHUỖI COMMIT
        FAKE_BACKSPACE,   // Backspace GIẢ, RỒI COMMIT
        FAKE_KEYS,        // Backspace GIẢ VÀ CHỮ MỚI ĐỀU LÀ PHÍM GIẢ, KHÔNG COMMIT
    };

    // Chon cach sua chu theo DUONG app noi voi Fcitx5 (telexkey::detectClientRoute), khong theo
    // ten tung app. Chi nhom GTK4 khong co surrounding text moi can biet ten (terminal hay khong).
    // Chu truoc con tro ma app bao co dung la chu bo go nghi dang hien khong.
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

    // `shownBefore`: chu bo go da dua vao app TRUOC lan sua nay (DirectOutput::shown()).
    EditMethod chooseEditMethod(const InputContext* ic, const engine::Edit& edit, const std::u32string_view shownBefore) {
        if (ic->capabilityFlags().test(CapabilityFlag::SurroundingText)) {
            if (edit.backspaces == 0) {
                return EditMethod::INSERT_ONLY;
            }
            if (surroundingEndsWith(ic, shownBefore)) {
                return EditMethod::SURROUNDING_TEXT;
            }
            // Surrounding text khong khop chu bo go da viet: xoa truc tiep se xoa nham. Vi du
            // Telegram Web (contenteditable trong Firefox) sau mot lan sua bao "bô\n" truoc con
            // tro thay vi "bô": xoa 1 ky tu xoa mat "\n" chu khong xoa "ô" -> "booj" ra "bôộ".
            // Phim gia di qua bo soan thao cua app nen xoa dung ky tu nguoi dung thay.
            TELEXKEY_DEBUG() << "   ↳ SỬA      SURROUNDING-LỆCH = CÓ  BỘ-GÕ-NGHĨ = \"" << engine::toUtf8(shownBefore)
                             << "\"  " << describeSurrounding(ic);
        }
        switch (telexkey::detectClientRoute(ic)) {
            case telexkey::ClientRoute::GTK3_MODULE:
                // Phim gia xep hang GDK nhung commit di ngay -> gui CA chu moi bang phim gia,
                // ke ca khi chi chen: commit chen ngang se vuot len truoc phim gia dang cho.
                return EditMethod::FAKE_KEYS;
            case telexkey::ClientRoute::GTK4_MODULE:
                if (edit.backspaces == 0) {
                    return EditMethod::INSERT_ONLY;
                }
                if (ic->capabilityFlags().test(CapabilityFlag::SurroundingText)) {
                    // O nhap chu GTK4 bao surrounding LỆCH: module GTK4 BỎ QUA PHÍM GIẢ, DEL THÌ
                    // HIỆN THÀNH KÝ TỰ RAC -> VẪN XOÁ TRỰC TIẾP LÀ IT SAI NHẤT.
                    return canDeleteSurrounding(ic) ? EditMethod::SURROUNDING_TEXT : EditMethod::FAKE_BACKSPACE;
                }
                // Den day la app GTK4 KHONG co surrounding text. O nhap chu GTK4 (GtkText, GtkTextView)
                // luon tra loi retrieve-surrounding nen co SurroundingText; chi widget terminal (VTE,
                // Ghostty...) thi khong -> coi la terminal, du ten app la gi (org.gnome.Console,
                // Ptyxis, Velocitty cua Linux Mint...). Module GTK4 bo qua phim gia nen chi con cach
                // ĐƯA KÝ TỰ DEL VÀO CHUỖI COMMIT: SHELL HIỂU DEL LÀ XOÁ MỘT KÝ TỰ.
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

    // Moi ky tu thanh mot phim gia theo keysym Unicode, vi du "ộ" -> 0x1001ed9, "n" -> 'n'.
    void sendTextAsFakeKeys(InputContext* ic, const std::string& text) {
        for (const char32_t ch : engine::fromUtf8(text)) {
            sendFakeKey(ic, Key(Key::keySymFromUnicode(ch)));
        }
    }

    // GO THANG: khong preedit, chu nam that trong app (khong gach chan). Xoa phan cu roi chen
    // phan moi theo cach chooseEditMethod chon. InputContextEventBlocker gom cac su kien lai
    // va gui cho app theo dung thu tu (tru khi frontend da tu chan).
    void applyEdit(InputContext* ic, const engine::Edit& edit, const std::u32string_view shownBefore) {
        if (edit.empty()) {
            return;
        }
        const EditMethod method = chooseEditMethod(ic, edit, shownBefore);
        TELEXKEY_DEBUG() << "   ↳ SỬA      XOÁ = " << edit.backspaces << "  CHÈN = \"" << edit.insert
                      << "\"  CÁCH = " << editMethodName(method) << "  " << describeSurrounding(ic);
        if (!frontendBlocksEvents(ic)) {
            std::optional<InputContextEventBlocker> blocker;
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
                // Mot chuoi duy nhat, vi du "\x7f\x7f\x7fộng": terminal ghi thang vao PTY
                // theo dung thu tu, shell xoa 3 ky tu roi chen "ộng".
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

// Doi focus / click chuot / doi bo go: chu da nam trong app nen khong mat gi,
// chi can quen tu dang go de khong xoa nham cho khac.
void TelexKeyEngine::reset(const InputMethodEntry&, InputContextEvent& event) {
    auto* state = event.inputContext()->propertyFor(&factory_);
    TELEXKEY_DEBUG() << "[ĐẶT-LẠI] SỰ-KIỆN = " << telexkey::eventName(event.type()) << "  ĐANG-HIỆN = \""
                  << engine::toUtf8(state->output_.shown()) << "\"";
    // Firefox (module GTK cua Fcitx5) goi reset sau MOI phim no tu xu ly. Xoa sach thi phim
    // sau khong nap lai duoc tu: "coongj" ra nguyen "coongj". Chi mat focus moi xoa sach.
    if (event.type() == EventType::InputContextReset) {
        state->forgetWord();
    } else {
        state->reset();
    }
}

void TelexKeyEngine::keyEvent(const InputMethodEntry&, KeyEvent& keyEvent) {
    if (keyEvent.isRelease()) {
        return;
    }

    // Nhan rieng Shift/Ctrl/Alt/Super/CapsLock: khong lam gi, giu nguyen tu dang go
    // (go "D", nha Shift, nhan lai Shift roi go "Doongf" van ra "Đồng").
    if (keyEvent.key().isModifier()) {
        return;
    }

    auto* ic = keyEvent.inputContext();
    auto* state = ic->propertyFor(&factory_);

    // Log theo nhom: dong [PHÍM] roi cac dong "↳" la nhung gi xay ra voi phim do.
    TELEXKEY_DEBUG() << "[PHÍM] " << keyEvent.key().toString();

    // Ranh gioi addon -> core: dich phim Fcitx5 sang kieu thuan cua core.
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
    // Khong filterAndAccept -> app nhan phim goc (chu thuong, Space, Enter/Tab/Ctrl+..., phim khong xu ly)
}

FCITX_ADDON_FACTORY(TelexKeyEngineFactory);
