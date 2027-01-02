#pragma once

#include <fcitx/addonfactory.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputcontextproperty.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/instance.h>

#include "direct_output.h"
#include "engine.h"

/// Trạng thái gõ của một InputContext: mỗi ô nhập liệu hoặc cửa sổ có bộ đệm riêng.
///
/// InputProcessor và DirectOutput là lớp core thuần, không kế thừa lớp của Fcitx5, nên được
/// bọc vào một InputContextProperty để Fcitx5 quản lý vòng đời.
/// Ví dụ: đang gõ "viê" ở ô A, chuyển sang ô B gõ "a" -> ô A vẫn giữ "viê" của riêng nó.
class TelexKeyState final : public fcitx::InputContextProperty {
public:
    TelexKeyState() : processor_(engine::makeTelex()) {}

    /// Quên hết: từ đang gõ và đoạn chữ đã biết. Dùng khi mất focus.
    ///
    /// Ví dụ: đang gõ "viê", chuyển cửa sổ -> reset(), quay lại gõ tiếp là từ mới.
    void reset() {
        processor_.reset();
        output_.reset();
    }

    /// Quên từ đang gõ nhưng giữ đoạn chữ đã biết, để phím sau nạp lại từ từ surrounding text.
    ///
    /// Dùng khi app tự gọi reset (không phải mất focus).
    /// Ví dụ: Firefox reset sau phím "c", gõ "oo" -> nạp lại "c" rồi thành "cô".
    void forgetWord() {
        processor_.reset();
        output_.forgetWord();
    }

    engine::InputProcessor processor_;
    engine::DirectOutput output_; // Gõ thẳng bằng Backspace giả: nhớ chữ đã đưa vào app.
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
