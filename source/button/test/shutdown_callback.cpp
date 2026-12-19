// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <thread>

#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;

    class ClosingButton final : public Button {
    public:
        MainWindows* owner = nullptr;
        HWND child = nullptr;
        std::atomic<bool> callback_finished{false};
        std::atomic<int> clicks{0};
        ErrorCode close_status = ErrorCode::INVALID_STATE;
        ErrorCode update_status = ErrorCode::INVALID_STATE;

    protected:
        void on_focus_gained() noexcept override { child = GetFocus(); }

        void on_click(const ButtonClickEvent&) noexcept override {
            ++clicks;
            close_status = owner->close();
            update_status = set_text("after close");
            callback_finished.store(true, std::memory_order_release);
        }
    };

    bool wait_for_callback(const ClosingButton& button) noexcept {
        for (int attempt = 0; attempt != 200; ++attempt) {
            if (button.callback_finished.load(std::memory_order_acquire)) {
                return true;
            }
            std::this_thread::yield();
        }
        return false;
    }
}  // namespace

int main() {
    using namespace view_ferry;
    ClosingButton button;
    MainWindows window;
    button.owner = &window;
    constexpr auto OK = ErrorCode::SUCCESS;
    VF_CHECK(button.set_text("Close from callback") == OK);
    VF_CHECK(button.set_size({180, 40}) == OK);
    VF_CHECK(window.construct() == OK && window.attach(button) == OK);
    VF_CHECK(window.show() == OK && button.focus() == OK);
    VF_CHECK(button.child != nullptr);
    SendMessageW(button.child, WM_KEYDOWN, VK_SPACE, 0);
    SendMessageW(button.child, WM_KEYUP, VK_SPACE, 0);
    VF_CHECK(wait_for_callback(button));
    VF_CHECK(button.clicks.load() == 1);
    VF_CHECK(button.close_status == ErrorCode::INVALID_STATE);
    VF_CHECK(button.update_status == OK);
    VF_CHECK(window.destruct() == OK);
    return 0;
}
