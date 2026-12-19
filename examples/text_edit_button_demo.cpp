// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <string>

#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/text_edit.hpp>

namespace {
    using namespace view_ferry;

    class ReadButton final : public Button {
    public:
        explicit ReadButton(TextEdit& source) noexcept : source_(source) {}

    private:
        void on_click(const ButtonClickEvent&) noexcept override {
            std::string value;
            if (source_.text(value) == ErrorCode::SUCCESS) {
                std::printf("TextEdit value: %s\n", value.c_str());
            }
        }

        TextEdit& source_;
    };
}  // namespace

int main() {
    using namespace view_ferry;
    TextEdit field;
    ReadButton button(field);
    MainWindows window;
    constexpr auto OK = ErrorCode::SUCCESS;
    if (field.set_text("Type here") != OK ||
        field.set_position({24, 24}) != OK || field.set_size({240, 40}) != OK ||
        button.set_text("Read field") != OK ||
        button.set_position({24, 80}) != OK || button.set_size({120, 40}) != OK ||
        window.construct() != OK || window.attach(field) != OK ||
        window.attach(button) != OK || window.show() != OK) {
        return 1;
    }
    while (window.state() == MainWindowsState::READY) {
        Sleep(50);
    }
    return window.destruct() == OK ? 0 : 1;
}
