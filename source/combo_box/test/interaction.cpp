// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/main_windows.hpp>

namespace {
    struct ChildHandle {
        HWND value = nullptr;
    };

    BOOL CALLBACK find_first_child(HWND child, LPARAM parameter) {
        auto& result = *reinterpret_cast<ChildHandle*>(parameter);
        if (!result.value) result.value = child;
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

    ComboBox combo;
    MainWindows window;
    constexpr auto OK = ErrorCode::SUCCESS;
    VF_CHECK(combo.set_items(std::vector<std::string>{"One", "Two", "Three"}) ==
             OK);
    VF_CHECK(combo.set_current_index(0) == OK);
    VF_CHECK(combo.set_position({10, 10}) == OK);
    VF_CHECK(combo.set_size({200, 36}) == OK);
    VF_CHECK(window.construct() == OK);
    VF_CHECK(window.set_title("ViewFerry ComboBox Interaction Test") == OK);
    VF_CHECK(window.set_size(240, 64) == OK);
    VF_CHECK(window.attach(combo) == OK);
    VF_CHECK(window.show() == OK);

    const auto native_window =
        FindWindowW(nullptr, L"ViewFerry ComboBox Interaction Test");
    VF_CHECK(native_window != nullptr);
    ChildHandle child;
    (void)EnumChildWindows(native_window, find_first_child,
                           reinterpret_cast<LPARAM>(&child));
    VF_CHECK(child.value != nullptr);

    SendMessageW(child.value, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(100, 18));
    SendMessageW(child.value, WM_LBUTTONUP, 0, MAKELPARAM(100, 18));

    std::size_t index = ComboBox::NO_SELECTION;
    VF_CHECK(combo.current_index(index) == OK && index == 1);
    VF_CHECK(window.destruct() == OK);
    return 0;
}
