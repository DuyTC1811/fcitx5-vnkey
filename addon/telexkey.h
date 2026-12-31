#pragma once

#include <fcitx/addonfactory.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputcontextproperty.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/instance.h>

#include "direct_output.h"
#include "engine.h"

// State theo tung InputContext (moi o nhap lieu / cua so co buffer rieng).
// InputProcessor va DirectOutput la lop core thuan, khong the ke thua lop cua Fcitx5,
// nen ta boc chung vao mot InputContextProperty de Fcitx5 quan ly vong doi.
class TelexKeyState final : public fcitx::InputContextProperty {
public:
    TelexKeyState() : processor_(engine::makeTelex()) {}

    void reset() {
        processor_.reset();
        output_.reset();
    }

    // App tu goi reset (khong phai mat focus): quen tu dang go, giu doan chu da biet de
    // phim sau nap lai tu tu surrounding text.
    void forgetWord() {
        processor_.reset();
        output_.forgetWord();
    }

    engine::InputProcessor processor_;
    engine::DirectOutput output_; // go thang bang backspace gia: nho chu da dua vao app
};

class TelexKeyEngine final : public fcitx::InputMethodEngine {
public:
    explicit TelexKeyEngine(fcitx::Instance* instance);

    void keyEvent(const fcitx::InputMethodEntry& entry, fcitx::KeyEvent& keyEvent) override;

    void reset(const fcitx::InputMethodEntry& entry, fcitx::InputContextEvent& event) override;

    void activate(const fcitx::InputMethodEntry& entry, fcitx::InputContextEvent& event) override;

private:
    fcitx::FactoryFor<TelexKeyState> factory_;
};

class TelexKeyEngineFactory final : public fcitx::AddonFactory {
public:
    fcitx::AddonInstance* create(fcitx::AddonManager* manager) override {
        return new TelexKeyEngine(manager->instance());
    }
};
