#include "vnkey.h"
#include "keymap.h"

#include <optional>
#include <set>
#include <string>

#include <fcitx-utils/key.h>
#include <fcitx/inputcontext.h>
#include <fcitx/surroundingtext.h>

#include "utils/client_route.h"
#include "utils/log.h"

using namespace fcitx;
using vnkey::describeSurrounding;

namespace {
    // Phim Backspace gia PHAI co keycode that: tren GNOME Wayland (frontend IBus) va
    // virtual-keyboard, app nhan phim theo keycode chu khong theo keysym. Keycode 0
    // -> app nhan phim rong, khong xoa gi, con chu moi van duoc commit -> chu bi du.
    // 22 = X keycode cua BackSpace (evdev KEY_BACKSPACE 14 + 8), khong doi theo layout.
    constexpr int kBackSpaceKeycode = 22;

    // App co gui surrounding text (o nhap GTK/Qt, trinh duyet...) thi hieu duoc lenh
    // xoa chu truc tiep. Terminal va app cu thi khong -> phai dung Backspace gia.
    bool canDeleteSurrounding(InputContext* ic) {
        return ic->capabilityFlags().test(CapabilityFlag::SurroundingText) && ic->surroundingText().isValid();
    }

    // Truoc khi go mot chu cai: nap lai tu ngay truoc con tro (sau Backspace, click chuot...)
    // de van them dau duoc ("viê|" + "tj" -> "việt"). Chi chu cai a-z, khong dau cau/so.
    void resumeWordBeforeCursor(InputContext* ic, VnKeyState& state, const engine::KeyInput& key) {
        const bool latinLetter = (key.ch >= U'a' && key.ch <= U'z') || (key.ch >= U'A' && key.ch <= U'Z');
        if (!latinLetter || key.ctrlOrAlt || !state.processor_.empty() || !canDeleteSurrounding(ic)) {
            return;
        }
        const SurroundingText& st = ic->surroundingText();
        if (st.cursor() != st.anchor()) {
            VNKEY_DEBUG() << "   ↳ NẠP-LẠI  BỎ-QUA = ĐANG-CHỌN-CHỮ";
            return; // dang chon chu: go se thay the vung chon
        }
        const std::u32string text = engine::fromUtf8(st.text());
        if (st.cursor() > text.size()) {
            VNKEY_WARN() << "   ↳ NẠP-LẠI  LỖI = CON-TRỎ-NGOÀI-ĐOẠN-CHỮ  CON-TRỎ = " << st.cursor()
                         << "  ĐỘ-DÀI = " << text.size();
            return;
        }
        const bool resumed =
                engine::resumeWord(state.processor_, state.output_, std::u32string_view(text).substr(0, st.cursor()));
        VNKEY_DEBUG() << "   ↳ NẠP-LẠI  KẾT-QUẢ = " << vnkey::yesNo(resumed) << "  ĐANG-HIỆN = \""
                      << engine::toUtf8(state.output_.shown()) << "\"  " << describeSurrounding(ic);
    }

    // GO THANG: khong preedit, chu nam that trong app (khong gach chan).
    // Xoa phan cu roi commit phan moi. Hai cach xoa:
    //   - deleteSurroundingText: app xoa + chen trong CUNG mot lan cap nhat -> dung thu tu,
    //     khong khung. Tren GNOME Wayland, phim gia di vong qua hang doi su kien cua
    //     compositor nen den SAU chu commit (chu bi du) va gay khung.
    //   - Backspace gia: chi dung khi app khong ho tro cach tren (terminal...).
    // InputContextEventBlocker gom cac su kien lai va gui cho app theo dung thu tu.
    //
    // Frontend xim, va dbus khi app bat KeyEventOrderFix (module GTK/Qt cua Fcitx5), da tu
    // chan su kien trong luc xu ly phim. Chan them lan nua tren cung IC thi Fcitx5 nem
    // invalid_argument ("setBlockEventToClient has invalid argument") va abort ca tien trinh:
    // moi app mat ban phim. Vi vay chi tu chan khi frontend chua chan.
    bool frontendBlocksEvents(const InputContext* ic) {
        const std::string_view frontend = ic->frontendName();
        return frontend == "xim" ||
               (frontend == "dbus" && ic->capabilityFlags().test(CapabilityFlag::KeyEventOrderFix));
    }

    // Terminal GTK4 (frontend dbus) khong gui surrounding text va module GTK4 bo qua phim gia:
    // chi con cach dua ky tu DEL vao chuoi commit. Module GTK4 khong bao co Terminal nen phai
    // nhan theo ten app (g_get_prgname(), xem dong [KÍCH-HOẠT] trong log).
    bool isGtk4Terminal(const InputContext* ic) {
        static const std::set<std::string> kGtk4Terminals = {
            "org.gnome.Console", // kgx: ten doan, chua kiem tra bang log
            "org.gnome.Ptyxis",  // ptyxis: ten doan, chua kiem tra bang log
        };
        return kGtk4Terminals.contains(ic->program());
    }

    enum class EditMethod {
        INSERT_ONLY,      // KHÔNG CẦN XOÁ, CHỈ COMMIT CHỮ MỚI
        SURROUNDING_TEXT, // APP TỰ XOÁ THEO LỆNH deleteSurroundingText, RỒI COMMIT
        DEL_IN_COMMIT,    // terminal: KÝ TỰ DEL (0x7F) NẰM NGAY ĐẦU CUỐI COMMIT
        FAKE_BACKSPACE,   // Backspace GIẢ, RỒI COMMIT
        FAKE_KEYS,        // Backspace GIẢI VÀ CỮ MỚI ĐỀU LÀ PHÍM GIẢ, KHÔNG COMMIT
    };

    // Chon cach sua chu theo DUONG app noi voi Fcitx5 (vnkey::detectClientRoute), khong theo
    // ten tung app. Chi nhom GTK4 khong co surrounding text moi can biet ten (terminal hay khong).
    EditMethod chooseEditMethod(InputContext* ic, const engine::Edit& edit) {
        if (ic->capabilityFlags().test(CapabilityFlag::SurroundingText)) {
            if (edit.backspaces == 0) {
                return EditMethod::INSERT_ONLY;
            }
            if (canDeleteSurrounding(ic)) {
                return EditMethod::SURROUNDING_TEXT;
            }
            return EditMethod::FAKE_BACKSPACE; // surrounding tam thoi khong hop le
        }
        switch (vnkey::detectClientRoute(ic)) {
            case vnkey::ClientRoute::GTK3_MODULE:
                // Phim gia xep hang GDK nhung commit di ngay -> gui CA chu moi bang phim gia,
                // ke ca khi chi chen: commit chen ngang se vuot len truoc phim gia dang cho.
                return EditMethod::FAKE_KEYS;
            case vnkey::ClientRoute::GTK4_MODULE:
                if (edit.backspaces == 0) {
                    return EditMethod::INSERT_ONLY;
                }
                // Module GTK4 bo qua phim gia: terminal thi dung DEL, app khac chua co cach.
                return isGtk4Terminal(ic) ? EditMethod::DEL_IN_COMMIT : EditMethod::FAKE_BACKSPACE;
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
            sendFakeKey(ic, Key(Key::keySymFromUnicode(static_cast<uint32_t>(ch))));
        }
    }

    void applyEdit(InputContext* ic, const engine::Edit& edit) {
        if (edit.empty()) {
            return;
        }
        const EditMethod method = chooseEditMethod(ic, edit);
        VNKEY_DEBUG() << "   ↳ SỬA      XOÁ = " << edit.backspaces << "  CHÈN = \"" << edit.insert
                      << "\"  CÁCH = " << editMethodName(method) << "  " << describeSurrounding(ic);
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

VnKeyEngine::VnKeyEngine(Instance* instance) : factory_([](InputContext&) { return new VnKeyState(); }) {
    instance->inputContextManager().registerProperty("vnkeyState", &factory_);
    VNKEY_INFO() << "[KHỞI-ĐỘNG] ĐÃ-NẠP = VNKEY  KIỂU-GÕ = TELEX  HIỂN-THỊ = GÕ-THẲNG";
}

void VnKeyEngine::activate(const InputMethodEntry&, InputContextEvent& event) {
    VNKEY_DEBUG() << "[KÍCH-HOẠT] " << vnkey::describeInputContext(event.inputContext());
    event.inputContext()->propertyFor(&factory_)->reset();
}

// Doi focus / click chuot / doi bo go: chu da nam trong app nen khong mat gi,
// chi can quen tu dang go de khong xoa nham cho khac.
void VnKeyEngine::reset(const InputMethodEntry&, InputContextEvent& event) {
    VNKEY_DEBUG() << "[ĐẶT-LẠI] SỰ-KIỆN = " << vnkey::eventName(event.type()) << "  ĐANG-HIỆN = \""
                  << engine::toUtf8(event.inputContext()->propertyFor(&factory_)->output_.shown()) << "\"";
    auto* state = event.inputContext()->propertyFor(&factory_);
    // Firefox (module GTK cua Fcitx5) goi reset sau MOI phim no tu xu ly. Xoa sach thi phim
    // sau khong nap lai duoc tu: "coongj" ra nguyen "coongj". Chi mat focus moi xoa sach.
    if (event.type() == EventType::InputContextReset) {
        state->forgetWord();
    } else {
        state->reset();
    }
}

void VnKeyEngine::keyEvent(const InputMethodEntry&, KeyEvent& keyEvent) {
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
    VNKEY_DEBUG() << "[PHÍM] " << keyEvent.key().toString();

    // Ranh gioi addon -> core: dich phim Fcitx5 sang kieu thuan cua core.
    const engine::KeyInput key = toKeyInput(keyEvent.key());
    resumeWordBeforeCursor(ic, *state, key);
    const engine::Result result = state->processor_.process(key);
    const engine::Edit edit = state->output_.apply(result, key);
    VNKEY_DEBUG() << "   ↳ XỬ-LÝ    " << vnkey::actionName(result.action) << "  CHỮ = \"" << result.text
                  << "\"  NUỐT-PHÍM = " << vnkey::yesNo(edit.consumeKey);

    applyEdit(ic, edit);
    if (edit.consumeKey) {
        keyEvent.filterAndAccept();
    }
    // Khong filterAndAccept -> app nhan phim goc (chu thuong, Space, Enter/Tab/Ctrl+..., phim khong xu ly)
}

FCITX_ADDON_FACTORY(VnKeyEngineFactory);
