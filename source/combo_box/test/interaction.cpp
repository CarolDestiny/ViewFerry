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

    struct PopupHandle {
        HWND value = nullptr;
    };

    BOOL CALLBACK find_first_child(HWND child, LPARAM parameter) {
        auto& result = *reinterpret_cast<ChildHandle*>(parameter);
        if (!result.value) result.value = child;
        return FALSE;
    }

    BOOL CALLBACK find_popup_window(HWND window, LPARAM parameter) {
        auto& result = *reinterpret_cast<PopupHandle*>(parameter);
        wchar_t class_name[32] = {};
        if (GetClassNameW(window, class_name,
                          static_cast<int>(sizeof(class_name) /
                                           sizeof(class_name[0]))) > 0 &&
            wcscmp(class_name, L"#32768") == 0 && IsWindowVisible(window)) {
            result.value = window;
            return FALSE;
        }
        return TRUE;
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

    PostMessageW(child.value, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(100, 18));
    PostMessageW(child.value, WM_LBUTTONUP, 0, MAKELPARAM(100, 18));

    PopupHandle popup;
    for (int attempt = 0; attempt < 100 && !popup.value; ++attempt) {
        EnumWindows(find_popup_window, reinterpret_cast<LPARAM>(&popup));
        Sleep(10);
    }
    VF_CHECK(popup.value != nullptr);
    RECT popup_rect = {};
    GetWindowRect(popup.value, &popup_rect);
    const auto popup_height = popup_rect.bottom - popup_rect.top;
    const auto second_item_y = popup_height / 2;
    SetCursorPos(popup_rect.left + 10, popup_rect.top + second_item_y);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);

    std::size_t index = ComboBox::NO_SELECTION;
    for (int attempt = 0; attempt < 100; ++attempt) {
        Sleep(10);
        if (combo.current_index(index) == OK && index == 1) {
            break;
        }
    }
    VF_CHECK(index == 1);
    VF_CHECK(window.destruct() == OK);
    return 0;
}
