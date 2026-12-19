// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <string>
#include <thread>

#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/text_edit.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;

    class ReadButton final : public Button {
    public:
        explicit ReadButton(TextEdit& source) noexcept : source_(source) {}

        HWND child = nullptr;
        std::atomic<bool> clicked{false};
        ErrorCode status = ErrorCode::INVALID_STATE;
        std::string observed;

    protected:
        void on_focus_gained() noexcept override { child = GetFocus(); }

        void on_click(const ButtonClickEvent&) noexcept override {
            std::string value;
            status = source_.text(value);
            if (status == ErrorCode::SUCCESS) {
                observed.swap(value);
            }
            clicked.store(true, std::memory_order_release);
        }

    private:
        TextEdit& source_;
    };

    bool wait_for_click(const ReadButton& button) noexcept {
        for (int attempt = 0; attempt != 200; ++attempt) {
            if (button.clicked.load(std::memory_order_acquire)) {
                return true;
            }
            std::this_thread::yield();
        }
        return false;
    }
}  // namespace

int main() {
    using namespace view_ferry;
    TextEdit field;
    ReadButton button(field);
    MainWindows window;
    constexpr auto OK = ErrorCode::SUCCESS;
    VF_CHECK(field.set_text("typed connection") == OK);
    VF_CHECK(field.set_position({24, 24}) == OK);
    VF_CHECK(field.set_size({240, 40}) == OK);
    VF_CHECK(button.set_text("Read field") == OK);
    VF_CHECK(button.set_position({24, 80}) == OK);
    VF_CHECK(button.set_size({120, 40}) == OK);
    VF_CHECK(window.construct() == OK);
    VF_CHECK(window.attach(field) == OK && window.attach(button) == OK);
    VF_CHECK(window.show() == OK && button.focus() == OK);
    VF_CHECK(button.child != nullptr);
    SendMessageW(button.child, WM_KEYDOWN, VK_SPACE, 0);
    SendMessageW(button.child, WM_KEYUP, VK_SPACE, 0);
    VF_CHECK(wait_for_click(button));
    VF_CHECK(button.status == OK && button.observed == "typed connection");
    VF_CHECK(window.destruct() == OK);
    return 0;
}
