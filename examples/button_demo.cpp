// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>

namespace {
    using namespace view_ferry;

    const std::string MOUSE_LABEL = "Mouse click";
    const std::string KEYBOARD_LABEL = "Keyboard click";

    class DemoButton final : public Button {
    private:
        void on_click(const ButtonClickEvent& event) noexcept override {
            const auto& label = event.source == ButtonClickSource::MOUSE
                                    ? MOUSE_LABEL
                                    : KEYBOARD_LABEL;
            if (set_text(label) != ErrorCode::SUCCESS) {
                std::fputs("Could not update the label.\n", stderr);
            }
            std::puts(label.c_str());
        }
    };
}  // namespace

int main() {
    DemoButton button;
    MainWindows window;
    constexpr auto OK = ErrorCode::SUCCESS;
    if (button.set_text("Click or press Space / Enter") != OK ||
        button.set_position({24, 24}) != OK ||
        button.set_size({240, 44}) != OK || window.construct() != OK ||
        window.attach(button) != OK || window.show() != OK ||
        button.focus() != OK) {
        return 1;
    }
    while (window.state() == MainWindowsState::READY) {
        Sleep(50);
    }
    return window.destruct() == OK ? 0 : 1;
}
