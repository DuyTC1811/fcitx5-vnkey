#include "vnkey.h"
#include "keymap.h"

#include <fcitx-utils/key.h>
#include <fcitx/inputcontext.h>
#include <fcitx/surroundingtext.h>

using namespace fcitx;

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

    // GO THANG: khong preedit, chu nam that trong app (khong gach chan).
    // Xoa phan cu roi commit phan moi. Hai cach xoa:
    //   - deleteSurroundingText: app xoa + chen trong CUNG mot lan cap nhat -> dung thu tu,
    //     khong khung. Tren GNOME Wayland, phim gia di vong qua hang doi su kien cua
    //     compositor nen den SAU chu commit (chu bi du) va gay khung.
    //   - Backspace gia: chi dung khi app khong ho tro cach tren (terminal...).
    // InputContextEventBlocker gom cac su kien lai va gui cho app theo dung thu tu.
    // Truoc khi go mot chu cai: nap lai tu ngay truoc con tro (sau Backspace, click chuot...)
    // de van them dau duoc ("viê|" + "tj" -> "việt"). Chi chu cai a-z, khong dau cau/so.
    void resumeWordBeforeCursor(InputContext* ic, VnKeyState& state, const engine::KeyInput& key) {
        const bool latinLetter = (key.ch >= U'a' && key.ch <= U'z') || (key.ch >= U'A' && key.ch <= U'Z');
        if (!latinLetter || key.ctrlOrAlt || !state.processor_.empty() || !canDeleteSurrounding(ic)) {
            return;
        }
        const SurroundingText& st = ic->surroundingText();
        if (st.cursor() != st.anchor()) {
            return; // dang chon chu: go se thay the vung chon
        }
        const std::u32string text = engine::fromUtf8(st.text());
        if (st.cursor() > text.size()) {
            return;
        }
        engine::resumeWord(state.processor_, state.output_, std::u32string_view(text).substr(0, st.cursor()));
    }

    void applyEdit(InputContext* ic, const engine::Edit& edit) {
        if (edit.empty()) {
            return;
        }
        InputContextEventBlocker blocker(ic);
        if (edit.backspaces > 0) {
            if (canDeleteSurrounding(ic)) {
                ic->deleteSurroundingText(-edit.backspaces, static_cast<unsigned int>(edit.backspaces));
            } else {
                const Key backspace(FcitxKey_BackSpace, KeyStates(), kBackSpaceKeycode);
                for (int i = 0; i < edit.backspaces; ++i) {
                    ic->forwardKey(backspace, false);
                    ic->forwardKey(backspace, true);
                }
            }
        }
        if (!edit.insert.empty()) {
            ic->commitString(edit.insert);
        }
    }
} // namespace

VnKeyEngine::VnKeyEngine(Instance* instance) :
    instance_(instance), factory_([](InputContext&) { return new VnKeyState(); }) {
    instance_->inputContextManager().registerProperty("vnkeyState", &factory_);
}

void VnKeyEngine::activate(const InputMethodEntry&, InputContextEvent& event) {
    event.inputContext()->propertyFor(&factory_)->reset();
}

// Doi focus / click chuot / doi bo go: chu da nam trong app nen khong mat gi,
// chi can quen tu dang go de khong xoa nham cho khac.
void VnKeyEngine::reset(const InputMethodEntry&, InputContextEvent& event) {
    event.inputContext()->propertyFor(&factory_)->reset();
}

void VnKeyEngine::keyEvent(const InputMethodEntry&, KeyEvent& keyEvent) {
    if (keyEvent.isRelease()) {
        return;
    }

    auto* ic = keyEvent.inputContext();
    auto* state = ic->propertyFor(&factory_);

    // Ranh gioi addon -> core: dich phim Fcitx5 sang kieu thuan cua core.
    const engine::KeyInput key = toKeyInput(keyEvent.key());
    resumeWordBeforeCursor(ic, *state, key);
    const engine::Result result = state->processor_.process(key);
    const engine::Edit edit = state->output_.apply(result, key);

    applyEdit(ic, edit);
    if (edit.consumeKey) {
        keyEvent.filterAndAccept();
    }
    // Khong filterAndAccept -> app nhan phim goc (chu thuong, Space, Enter/Tab/Ctrl+..., phim khong xu ly)
}

FCITX_ADDON_FACTORY(VnKeyEngineFactory);
