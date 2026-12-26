// addon/keymap.cpp
#include "keymap.h"

#include <fcitx-utils/keysym.h>

namespace fcitx {
    engine::KeyInput toKeyInput(const Key& key) {
        using Special = engine::KeyInput::Special;

        engine::KeyInput out;

        const KeyStates states = key.states();
        out.shift = states.test(KeyState::Shift);
        out.ctrlOrAlt = states.test(KeyState::Ctrl) || states.test(KeyState::Alt) || states.test(KeyState::Super);

        switch (key.sym()) {
            case FcitxKey_BackSpace:
                out.special = Special::BACKSPACE;
                return out;
            case FcitxKey_Escape:
                out.special = Special::ESCAPE;
                return out;
            case FcitxKey_space:
                out.special = Special::SPACE;
                return out;
            case FcitxKey_Return:
            case FcitxKey_KP_Enter:
                out.special = Special::ENTER;
                return out;
            case FcitxKey_Delete:
                out.special = Special::DELETE;
                return out;
            case FcitxKey_Tab:
                out.special = Special::TAB;
                return out;
            default:
                break;
        }

        out.ch = Key::keySymToUnicode(key.sym());
        return out;
    }
} // namespace fcitx
