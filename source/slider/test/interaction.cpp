// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/slider.hpp>

namespace {
    struct ChildHandle {
        HWND value = nullptr;
    };

    BOOL CALLBACK find_first_child(HWND child, LPARAM parameter) {
        auto& result = *reinterpret_cast<ChildHandle*>(parameter);
        if (!result.value) {
            result.value = child;
        }
        return FALSE;
    }
}  // namespace

#define VF_CHECK(expression)                             \
    do {                                                 \
        if (!(expression)) {                             \
            std::fprintf(stderr, "Line %d\n", __LINE__); \
            return 1;                                    \
        }                                                \
    } while (false)

int main() {
    using namespace view_ferry;

    Slider slider;
    MainWindows window;
    constexpr auto OK = ErrorCode::SUCCESS;
    VF_CHECK(slider.set_range(0, 100) == OK);
    VF_CHECK(slider.set_value(10) == OK);
    VF_CHECK(slider.set_position({10, 10}) == OK);
    VF_CHECK(slider.set_size({200, 32}) == OK);
    VF_CHECK(window.construct() == OK);
    VF_CHECK(window.set_title("ViewFerry Slider Interaction Test") == OK);
    VF_CHECK(window.set_size(240, 64) == OK);
    VF_CHECK(window.attach(slider) == OK);
    VF_CHECK(window.show() == OK);

    const auto native_window =
        FindWindowW(nullptr, L"ViewFerry Slider Interaction Test");
    VF_CHECK(native_window != nullptr);
    ChildHandle child;
    (void)EnumChildWindows(native_window, find_first_child,
                           reinterpret_cast<LPARAM>(&child));
    VF_CHECK(child.value != nullptr);

    SendMessageW(child.value, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(20, 16));
    SendMessageW(child.value, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(190, 16));
    SendMessageW(child.value, WM_LBUTTONUP, 0, MAKELPARAM(190, 16));

    int value = 0;
    VF_CHECK(slider.value(value) == OK);
    VF_CHECK(value >= 85);
    VF_CHECK(window.destruct() == OK);
    return 0;
}
