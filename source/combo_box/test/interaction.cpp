// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/main_windows.hpp>

namespace {
    struct CompositionProbe : view_ferry::ComboBox {
        void on_key_down(const view_ferry::KeyEvent& event) noexcept override {
            using Phase = view_ferry::TextCompositionPhase;
            Phase phase = Phase::CANCEL;
            switch (event.key) {
                case VK_F2:
                    phase = Phase::UPDATE;
                    break;
                case VK_F3:
                    phase = Phase::COMMIT;
                    break;
                case VK_F6:
                    break;
                default:
                    ComboBox::on_key_down(event);
                    return;
            }
            const std::string text = "\xe4\xba\x8c";
            on_text_composition({phase, text});
        }
    };

    struct ChildHandle {
        HWND value = nullptr;
    };

    BOOL CALLBACK find_first_child(HWND child, LPARAM parameter) {
        auto& result = *reinterpret_cast<ChildHandle*>(parameter);
        if (!result.value) result.value = child;
        return FALSE;
    }

    BOOL CALLBACK find_popup_window(HWND window, LPARAM parameter) {
        auto& result = *reinterpret_cast<ChildHandle*>(parameter);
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
    HWND wait_for_popup(DWORD thread) noexcept {
        for (int attempt = 0; attempt < 100; ++attempt) {
            ChildHandle popup;
            EnumThreadWindows(thread, find_popup_window,
                              reinterpret_cast<LPARAM>(&popup));
            GUITHREADINFO info = {};
            info.cbSize = sizeof(info);
            if (popup.value && GetGUIThreadInfo(thread, &info) &&
                (info.flags & GUI_INMENUMODE)) {
                return popup.value;
            }
            Sleep(10);
        }
        return nullptr;
    }

    int highlighted(HWND popup) noexcept {
        MENUBARINFO info = {};
        info.cbSize = sizeof(info);
        if (!GetMenuBarInfo(popup, OBJID_CLIENT, 0, &info)) {
            return -2;
        }
        for (int i = 0; i < GetMenuItemCount(info.hMenu); ++i) {
            const auto flags = GetMenuState(info.hMenu, i, MF_BYPOSITION);
            if (flags != static_cast<UINT>(-1) && (flags & MF_HILITE)) {
                return i;
            }
        }
        return -1;
    }

    bool menu_is_closed(DWORD thread) noexcept {
        for (int attempt = 0; attempt < 100; ++attempt) {
            GUITHREADINFO info = {};
            info.cbSize = sizeof(info);
            if (GetGUIThreadInfo(thread, &info) &&
                !(info.flags & GUI_INMENUMODE)) {
                return true;
            }
            Sleep(10);
        }
        return false;
    }

    void key(HWND window, WPARAM code) noexcept {
        SendMessageW(window, WM_KEYDOWN, code, 0);
        SendMessageW(window, WM_KEYUP, code, 0);
    }

    void click(HWND window, int x, int y) noexcept {
        SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
        SendMessageW(window, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
    }
}  // namespace

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;

    CompositionProbe combo;
    ComboBox other;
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

    const auto thread = GetWindowThreadProcessId(child.value, nullptr);
    const auto popup = wait_for_popup(thread);
    VF_CHECK(popup != nullptr);
    // Post keys to the menu owner without moving the desktop cursor.
    // Wait for each native highlight instead of assuming a starting row.
    int row = highlighted(popup);
    VF_CHECK(row >= -1);
    for (int i = 0; i < 3 && row != 1; ++i) {
        const int previous = row;
        VF_CHECK(PostMessageW(child.value, WM_KEYDOWN, VK_DOWN, 1));
        for (int attempt = 0; attempt < 100 && row == previous; ++attempt) {
            Sleep(5);
            row = highlighted(popup);
        }
        VF_CHECK(row >= 0 && row != previous);
    }
    VF_CHECK(row == 1);
    VF_CHECK(PostMessageW(child.value, WM_KEYDOWN, VK_RETURN, 1));

    std::size_t index = ComboBox::NO_SELECTION;
    for (int attempt = 0; attempt < 100; ++attempt) {
        Sleep(10);
        if (combo.current_index(index) == OK && index == 1) {
            break;
        }
    }
    VF_CHECK(index == 1);
    key(child.value, VK_DOWN);
    VF_CHECK(combo.current_index(index) == OK && index == 2);
    key(child.value, VK_UP);
    VF_CHECK(combo.current_index(index) == OK && index == 1);

    VF_CHECK(combo.set_editable(true) == OK);
    click(child.value, 10, 18);
    VF_CHECK(menu_is_closed(thread));
    key(child.value, VK_END);
    SendMessageW(child.value, WM_CHAR, L'!', 0);
    std::string text;
    VF_CHECK(combo.text(text) == OK && text == "Two!");
    VF_CHECK(combo.current_index(index) == OK &&
             index == ComboBox::NO_SELECTION);
    key(child.value, VK_LEFT);
    key(child.value, VK_DELETE);
    VF_CHECK(combo.text(text) == OK && text == "Two");
    VF_CHECK(combo.current_index(index) == OK && index == 1);

    click(child.value, 7, 18);
    SendMessageW(child.value, WM_CHAR, L'!', 0);
    VF_CHECK(combo.text(text) == OK && text == "!Two");
    key(child.value, VK_BACK);
    VF_CHECK(combo.text(text) == OK && text == "Two");

    SendMessageW(child.value, WM_KEYDOWN, VK_CONTROL, 0);
    key(child.value, 'A');
    SendMessageW(child.value, WM_KEYUP, VK_CONTROL, 0);
    SendMessageW(child.value, WM_CHAR, 0x4e8c, 0);
    SendMessageW(child.value, WM_CHAR, 0xd83d, 0);
    SendMessageW(child.value, WM_CHAR, 0xde00, 0);
    VF_CHECK(combo.text(text) == OK && text == "\xe4\xba\x8c\xf0\x9f\x98\x80");
    key(child.value, VK_BACK);
    VF_CHECK(combo.text(text) == OK && text == "\xe4\xba\x8c");
    key(child.value, VK_HOME);
    key(child.value, VK_DELETE);
    VF_CHECK(combo.text(text) == OK && text.empty());

    key(child.value, VK_F2);
    VF_CHECK(combo.text(text) == OK && text.empty());
    key(child.value, VK_F6);
    VF_CHECK(combo.text(text) == OK && text.empty());
    key(child.value, VK_F2);
    key(child.value, VK_F3);
    VF_CHECK(combo.text(text) == OK && text == "\xe4\xba\x8c");
    key(child.value, VK_BACK);
    VF_CHECK(combo.text(text) == OK && text.empty());

    // Only the arrow opens the editable dropdown. Escape leaves text intact.
    VF_CHECK(PostMessageW(child.value, WM_LBUTTONDOWN, MK_LBUTTON,
                          MAKELPARAM(192, 18)));
    VF_CHECK(PostMessageW(child.value, WM_LBUTTONUP, 0, MAKELPARAM(192, 18)));
    VF_CHECK(wait_for_popup(thread) != nullptr);
    VF_CHECK(PostMessageW(child.value, WM_KEYDOWN, VK_ESCAPE, 0));
    VF_CHECK(menu_is_closed(thread));
    VF_CHECK(combo.text(text) == OK && text.empty());

    // A background list replacement closes the old menu. Its commands
    // must never select a row in the replacement snapshot.
    VF_CHECK(PostMessageW(child.value, WM_KEYDOWN, VK_F4, 0));
    VF_CHECK(wait_for_popup(thread) != nullptr);
    VF_CHECK(combo.set_items({"New", "Items"}) == OK);
    VF_CHECK(menu_is_closed(thread));
    VF_CHECK(combo.current_index(index) == OK &&
             index == ComboBox::NO_SELECTION);

    // Disabling during a popup cancels it and suppresses WM_CHAR too.
    VF_CHECK(PostMessageW(child.value, WM_KEYDOWN, VK_F4, 0));
    VF_CHECK(wait_for_popup(thread) != nullptr);
    VF_CHECK(combo.disable() == OK);
    VF_CHECK(menu_is_closed(thread));
    SendMessageW(child.value, WM_CHAR, L'x', 0);
    VF_CHECK(combo.text(text) == OK && text.empty());
    VF_CHECK(combo.enable() == OK);

    VF_CHECK(other.set_size({10, 10}) == OK);
    VF_CHECK(window.attach(other) == OK);
    VF_CHECK(combo.focus() == OK);
    VF_CHECK(PostMessageW(child.value, WM_KEYDOWN, VK_F4, 0));
    VF_CHECK(wait_for_popup(thread) != nullptr);
    VF_CHECK(other.focus() == OK);
    VF_CHECK(menu_is_closed(thread));
    SendMessageW(child.value, WM_CHAR, L'y', 0);
    VF_CHECK(combo.text(text) == OK && text.empty());
    VF_CHECK(window.detach(other) == OK);
    VF_CHECK(window.detach(combo) == OK);
    VF_CHECK(window.attach(combo) == OK);
    VF_CHECK(combo.focus() == OK);
    ChildHandle replacement;
    (void)EnumChildWindows(native_window, find_first_child,
                           reinterpret_cast<LPARAM>(&replacement));
    VF_CHECK(replacement.value != nullptr);
    SendMessageW(replacement.value, WM_CHAR, L'z', 0);
    VF_CHECK(combo.text(text) == OK && text == "z");
    VF_CHECK(window.destruct() == OK);
    return 0;
}
