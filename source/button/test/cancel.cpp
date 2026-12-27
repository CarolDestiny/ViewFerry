// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <view_ferry/button.hpp>
#include <view_ferry/check_box.hpp>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return false;                                                 \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    template <typename T>
    struct Probe : T {
        std::atomic<HWND> native{nullptr};
        std::atomic<unsigned> cancellations{0};
        std::atomic<bool> valid{true};
        void on_focus_gained() noexcept override { native = GetFocus(); }
        void on_cancel() noexcept override {
            if (!native || GetFocus() != native || GetCapture() == native ||
                GetWindowThreadProcessId(native, nullptr) !=
                    GetCurrentThreadId()) {
                valid = false;
            }
            ++cancellations;
        }
    };

    struct Action final : Probe<Button> {
        std::atomic<unsigned> clicks{0};
        void on_click(const ButtonClickEvent&) noexcept override { ++clicks; }
    };

    bool send(HWND control, UINT message, WPARAM key, LPARAM data = 1) {
        DWORD_PTR result = 0;
        return SendMessageTimeoutW(control, message, key, data,
                                   SMTO_ABORTIFHUNG, 3000, &result) != 0;
    }

    template <typename T>
    bool exercise(Probe<T>& control, Control& other) {
        VF_CHECK(control.focus() == OK);
        const HWND window = control.native;
        VF_CHECK(window && send(window, WM_KEYDOWN, VK_SHIFT) &&
                 send(window, WM_KEYDOWN, VK_ESCAPE) &&
                 send(window, WM_KEYUP, VK_SHIFT) &&
                 send(window, WM_KEYDOWN, VK_CONTROL) &&
                 send(window, WM_KEYDOWN, VK_ESCAPE) &&
                 send(window, WM_KEYUP, VK_CONTROL) &&
                 send(window, WM_KEYDOWN, VK_ESCAPE, 1L << 30));
        VF_CHECK(other.focus() == OK && send(window, WM_KEYDOWN, VK_ESCAPE));
        VF_CHECK(control.cancellations == 0 && control.focus() == OK);
        VF_CHECK(send(window, WM_KEYDOWN, VK_SPACE) &&
                 send(window, WM_KEYDOWN, VK_ESCAPE) &&
                 send(window, WM_KEYUP, VK_SPACE));
        VF_CHECK(control.cancellations == 1 && control.valid);
        VF_CHECK(send(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 8)) &&
                 send(window, WM_KEYDOWN, VK_ESCAPE) &&
                 send(window, WM_LBUTTONUP, 0, MAKELPARAM(8, 8)));
        VF_CHECK(control.cancellations == 2 && control.valid);
        VF_CHECK(control.disable() == OK &&
                 send(window, WM_KEYDOWN, VK_ESCAPE));
        VF_CHECK(control.cancellations == 2 && control.enable() == OK);
        return true;
    }

    bool run() {
        Action action;
        Probe<CheckBox> option;
        MainWindows window;
        VF_CHECK(action.set_size({120, 32}) == OK &&
                 option.set_position({0, 40}) == OK &&
                 option.set_size({120, 32}) == OK && window.construct() == OK &&
                 window.attach(action) == OK && window.attach(option) == OK &&
                 window.show() == OK);
        VF_CHECK(exercise(action, option) && exercise(option, action));
        bool checked = true;
        VF_CHECK(action.clicks == 0 && option.is_checked(checked) == OK &&
                 !checked);
        VF_CHECK(action.focus() == OK &&
                 send(action.native, WM_KEYDOWN, VK_RETURN) &&
                 send(action.native, WM_KEYUP, VK_RETURN) &&
                 action.clicks == 1);
        // An initial focus request queued during show must preserve a
        // press that has already reached a different child.
        VF_CHECK(
            option.focus() == OK &&
            send(action.native, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 8)) &&
            option.focus_if_unset() == OK &&
            send(action.native, WM_LBUTTONUP, 0, MAKELPARAM(8, 8)) &&
            action.clicks == 2);
        return window.destruct() == OK;
    }
}  // namespace

int main() { return run() ? 0 : 1; }
