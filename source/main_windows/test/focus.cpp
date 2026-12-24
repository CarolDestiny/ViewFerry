// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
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

    struct Probe : Control {
        int gained = 0;
        int lost = 0;
        HWND native = nullptr;

        void on_focus_gained() noexcept override {
            native = GetFocus();
            ++gained;
        }
        void on_focus_lost() noexcept override { ++lost; }
        void on_key_down(const KeyEvent& event) noexcept override {
            // Set the synthetic Shift state on the receiving UI thread.
            if (event.key == VK_F2) {
                BYTE keys[256] = {};
                if (GetKeyboardState(keys)) {
                    keys[VK_SHIFT] = 0x80;
                    SetKeyboardState(keys);
                }
            }
        }
    };

    struct Passive final : Control {
        bool on_tab_stop() const noexcept override { return false; }
    };
}  // namespace

int main() {
    using namespace view_ferry;
    MainWindows window;
    Probe first;
    Probe second;
    bool focused = false;

    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(first) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(second) == ErrorCode::SUCCESS);
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    VF_CHECK(first.show() == ErrorCode::SUCCESS);
    VF_CHECK(second.show() == ErrorCode::SUCCESS);

    VF_CHECK(first.focus() == ErrorCode::SUCCESS);
    VF_CHECK(first.is_focused(focused) == ErrorCode::SUCCESS && focused);
    VF_CHECK(second.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(first.gained == 1 && first.lost == 0);

    VF_CHECK(second.focus() == ErrorCode::SUCCESS);
    VF_CHECK(first.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(second.is_focused(focused) == ErrorCode::SUCCESS && focused);
    VF_CHECK(first.gained == 1 && first.lost == 1);
    VF_CHECK(second.gained == 1 && second.lost == 0);

    VF_CHECK(second.hide() == ErrorCode::SUCCESS);
    VF_CHECK(second.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(second.lost == 1);
    VF_CHECK(first.focus() == ErrorCode::SUCCESS);
    VF_CHECK(first.is_focused(focused) == ErrorCode::SUCCESS && focused);

    Passive parent;
    Probe nested;
    Probe last;
    VF_CHECK(window.attach(parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(nested, parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(last) == ErrorCode::SUCCESS);
    VF_CHECK(parent.disable() == ErrorCode::SUCCESS);
    VF_CHECK(nested.focus() == ErrorCode::INVALID_STATE);
    VF_CHECK(PostMessageW(first.native, WM_KEYDOWN, VK_TAB, 0));
    VF_CHECK(last.is_focused(focused) == ErrorCode::SUCCESS && focused);
    VF_CHECK(parent.enable() == ErrorCode::SUCCESS);
    SendMessageW(last.native, WM_KEYDOWN, VK_F2, 0);
    VF_CHECK(PostMessageW(last.native, WM_KEYDOWN, VK_TAB, 0));
    VF_CHECK(nested.is_focused(focused) == ErrorCode::SUCCESS && focused);

    VF_CHECK(window.detach(last) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(nested) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(second) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(first) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
