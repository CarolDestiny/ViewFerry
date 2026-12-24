// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/radio_button.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    struct Probe final : view_ferry::RadioButton {
        HWND native = nullptr;
        void on_focus_gained() noexcept override { native = GetFocus(); }
    };
}  // namespace

int main() {
    using namespace view_ferry;
    Probe alpha;
    Probe beta;
    Probe independent;
    MainWindows window;
    MainWindows other_window;
    bool checked = false;
    const auto ok = ErrorCode::SUCCESS;
    VF_CHECK(alpha.set_group("connection") == ok &&
             beta.set_group("connection") == ok &&
             independent.set_group("connection") == ok);
    VF_CHECK(alpha.set_checked(true) == ok && beta.set_checked(true) == ok);
    VF_CHECK(independent.set_checked(true) == ok);
    VF_CHECK(window.construct() == ok && other_window.construct() == ok);
    VF_CHECK(other_window.attach(independent) == ok);
    VF_CHECK(window.attach(alpha) == ok && window.attach(beta) == ok);
    VF_CHECK(alpha.is_checked(checked) == ok && !checked);
    VF_CHECK(beta.is_checked(checked) == ok && checked);
    VF_CHECK(independent.is_checked(checked) == ok && checked);
    VF_CHECK(alpha.set_text("Network") == ok);
    VF_CHECK(window.show() == ok && alpha.focus() == ok);
    SendMessageW(alpha.native, WM_KEYDOWN, VK_SPACE, 0);
    SendMessageW(alpha.native, WM_KEYUP, VK_SPACE, 0);
    VF_CHECK(alpha.is_checked(checked) == ok && checked);
    VF_CHECK(beta.is_checked(checked) == ok && !checked);
    VF_CHECK(beta.disable() == ok);
    SendMessageW(alpha.native, WM_KEYDOWN, VK_RIGHT, 0);
    VF_CHECK(beta.is_checked(checked) == ok && !checked);
    VF_CHECK(beta.enable() == ok);
    SendMessageW(alpha.native, WM_KEYDOWN, VK_RIGHT, 0);
    VF_CHECK(beta.is_focused(checked) == ok && checked);
    VF_CHECK(beta.is_checked(checked) == ok && checked);
    VF_CHECK(window.detach(beta) == ok);
    VF_CHECK(alpha.set_checked(true) == ok);
    VF_CHECK(window.attach(beta) == ok);
    VF_CHECK(alpha.is_checked(checked) == ok && !checked);
    VF_CHECK(beta.set_group("") == ok && alpha.set_checked(true) == ok);
    VF_CHECK(beta.is_checked(checked) == ok && checked);
    VF_CHECK(window.destruct() == ok && other_window.destruct() == ok);
    return 0;
}
