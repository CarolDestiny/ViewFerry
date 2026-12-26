// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <string>
#include <vector>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/main_windows.hpp>

namespace {
    struct CompositionProbe : view_ferry::ComboBox {
        std::atomic<unsigned> selections{0};
        std::atomic<unsigned> edits{0};
        std::atomic<std::size_t> last{NO_SELECTION};
        std::atomic<DWORD> thread{0};
        std::atomic<bool> valid{true};

        void on_selection_edited(std::size_t choice) noexcept override {
            thread = GetCurrentThreadId();
            last = choice;
            ++selections;
        }

        void on_text_edited(const std::string& value) noexcept override {
            using view_ferry::ErrorCode;
            std::string actual;
            if (thread != GetCurrentThreadId() ||
                text(actual) != ErrorCode::SUCCESS || actual != value) {
                valid = false;
            }
            if (value == "z") {
                // Replacing the control's storage must leave the callback
                // argument stable and must not emit a second edit.
                if (set_text("replaced") != ErrorCode::SUCCESS ||
                    value != "z") {
                    valid = false;
                }
            }
            ++edits;
        }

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
    bool popup_owner(DWORD thread, HWND owner, GUITHREADINFO& info) noexcept {
        info = {};
        info.cbSize = sizeof(info);
        return GetGUIThreadInfo(thread, &info) &&
               (info.flags & GUI_POPUPMENUMODE) &&
               info.hwndMenuOwner == owner && info.hwndFocus == owner;
    }

    HMENU popup_menu(HWND popup) noexcept {
        MENUBARINFO bar = {};
        bar.cbSize = sizeof(bar);
        return GetMenuBarInfo(popup, OBJID_CLIENT, 0, &bar) ? bar.hMenu
                                                            : nullptr;
    }

    HWND wait_for_popup(DWORD thread, HWND owner) noexcept {
        for (int attempt = 0; attempt < 100; ++attempt) {
            ChildHandle popup;
            GUITHREADINFO info = {};
            if (popup_owner(thread, owner, info)) {
                EnumThreadWindows(thread, find_popup_window,
                                  reinterpret_cast<LPARAM>(&popup));
                if (popup.value &&
                    GetMenuItemCount(popup_menu(popup.value)) > 0) {
                    return popup.value;
                }
            }
            Sleep(10);
        }
        return nullptr;
    }

    int highlighted(HWND popup) noexcept {
        const auto menu = popup_menu(popup);
        const auto count = GetMenuItemCount(menu);
        if (!menu || count < 0) {
            return -2;
        }
        for (int i = 0; i < count; ++i) {
            const auto flags = GetMenuState(menu, i, MF_BYPOSITION);
            if (flags != static_cast<UINT>(-1) && (flags & MF_HILITE)) {
                return i;
            }
        }
        return -1;
    }

    bool wait_for_row(HWND popup, DWORD thread, HWND owner, int expected,
                      UINT key, DWORD navigation_start) noexcept {
        int row = -2;
        GUITHREADINFO info = {};
        while (IsWindow(popup) && GetTickCount() - navigation_start < 1500) {
            row = highlighted(popup);
            if (row == expected && popup_owner(thread, owner, info)) {
                return true;
            }
            Sleep(5);
        }
        (void)popup_owner(thread, owner, info);
        std::fprintf(
            stderr,
            "Popup key %u: expected row %d, observed %d "
            "(flags %#lx, focus %p, menu owner %p, expected owner %p)\n",
            key, expected, row, info.flags, static_cast<void*>(info.hwndFocus),
            static_cast<void*>(info.hwndMenuOwner), static_cast<void*>(owner));
        return false;
    }

    bool post_menu_key(HWND owner, UINT key, bool released = false) noexcept {
        const auto layout =
            GetKeyboardLayout(GetWindowThreadProcessId(owner, nullptr));
        const auto scan = MapVirtualKeyExW(key, MAPVK_VK_TO_VSC_EX, layout);
        if (!scan) {
            return false;
        }

        // Supply one physical-key transition's scan and extended-key fields
        // without changing the desktop's keyboard state.
        auto data = 1u | ((scan & 0xffu) << 16);
        if (scan & 0xff00u) {
            data |= 1u << 24;
        }
        if (released) {
            data |= 0xc0000000u;
        }
        return PostMessageW(owner, released ? WM_KEYUP : WM_KEYDOWN, key,
                            static_cast<LPARAM>(data)) != FALSE;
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

    DWORD process = 0;
    const auto thread = GetWindowThreadProcessId(child.value, &process);
    VF_CHECK(thread && process == GetCurrentProcessId());
    VF_CHECK(PostMessageW(child.value, WM_LBUTTONDOWN, MK_LBUTTON,
                          MAKELPARAM(100, 18)));
    VF_CHECK(PostMessageW(child.value, WM_LBUTTONUP, 0, MAKELPARAM(100, 18)));

    const auto popup = wait_for_popup(thread, child.value);
    VF_CHECK(popup != nullptr);
    VF_CHECK(GetMenuItemCount(popup_menu(popup)) == 3);

    // Send the menu keys to the focused owner. Establish a highlighted row
    // before navigating to the middle entry.
    const auto navigation_start = GetTickCount();
    int row = highlighted(popup);
    VF_CHECK(row >= -1 && row < 3);
    if (row == -1) {
        VF_CHECK(post_menu_key(child.value, VK_DOWN));
        VF_CHECK(wait_for_row(popup, thread, child.value, 0, VK_DOWN,
                              navigation_start));
        row = 0;
    }
    if (row != 1) {
        const UINT direction = row == 0 ? VK_DOWN : VK_UP;
        VF_CHECK(post_menu_key(child.value, direction));
        VF_CHECK(wait_for_row(popup, thread, child.value, 1, direction,
                              navigation_start));
    }
    VF_CHECK(highlighted(popup) == 1);
    VF_CHECK(post_menu_key(child.value, VK_RETURN));

    std::size_t index = ComboBox::NO_SELECTION;
    for (int attempt = 0; attempt < 100; ++attempt) {
        Sleep(10);
        if (combo.current_index(index) == OK && index == 1) {
            break;
        }
    }
    VF_CHECK(index == 1);
    VF_CHECK(post_menu_key(child.value, VK_RETURN, true));
    VF_CHECK(combo.selections == 1 && combo.last == 1 && combo.edits == 0 &&
             combo.thread == thread);
    key(child.value, VK_DOWN);
    VF_CHECK(combo.current_index(index) == OK && index == 2);
    key(child.value, VK_UP);
    VF_CHECK(combo.current_index(index) == OK && index == 1);

    VF_CHECK(combo.selections == 3 && combo.last == 1 && combo.edits == 0);
    VF_CHECK(combo.set_editable(true) == OK);
    click(child.value, 10, 18);
    VF_CHECK(menu_is_closed(thread));
    key(child.value, VK_END);
    SendMessageW(child.value, WM_CHAR, L'!', 0);
    std::string text;
    VF_CHECK(combo.text(text) == OK && text == "Two!");
    VF_CHECK(combo.edits == 1 && combo.selections == 3);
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

    const auto before_composition = combo.edits.load();
    key(child.value, VK_F2);
    VF_CHECK(combo.text(text) == OK && text.empty());
    key(child.value, VK_F6);
    VF_CHECK(combo.text(text) == OK && text.empty());
    key(child.value, VK_F2);
    VF_CHECK(combo.edits == before_composition);
    key(child.value, VK_F3);
    VF_CHECK(combo.edits == before_composition + 1);
    VF_CHECK(combo.text(text) == OK && text == "\xe4\xba\x8c");
    key(child.value, VK_BACK);
    VF_CHECK(combo.text(text) == OK && text.empty());

    const auto before_cancel = combo.edits.load();
    // Only the arrow opens the editable dropdown. Escape leaves text intact.
    VF_CHECK(PostMessageW(child.value, WM_LBUTTONDOWN, MK_LBUTTON,
                          MAKELPARAM(192, 18)));
    VF_CHECK(PostMessageW(child.value, WM_LBUTTONUP, 0, MAKELPARAM(192, 18)));
    const auto editable_popup = wait_for_popup(thread, child.value);
    VF_CHECK(editable_popup != nullptr);
    VF_CHECK(post_menu_key(child.value, VK_ESCAPE));
    VF_CHECK(menu_is_closed(thread));
    VF_CHECK(combo.text(text) == OK && text.empty());

    // A background list replacement closes the old menu. Its commands
    // must never select a row in the replacement snapshot.
    VF_CHECK(PostMessageW(child.value, WM_KEYDOWN, VK_F4, 0));
    VF_CHECK(wait_for_popup(thread, child.value) != nullptr);
    VF_CHECK(combo.set_items({"New", "Items"}) == OK);
    VF_CHECK(menu_is_closed(thread));
    VF_CHECK(combo.current_index(index) == OK &&
             index == ComboBox::NO_SELECTION);

    // Disabling during a popup cancels it and suppresses WM_CHAR too.
    VF_CHECK(PostMessageW(child.value, WM_KEYDOWN, VK_F4, 0));
    VF_CHECK(wait_for_popup(thread, child.value) != nullptr);
    VF_CHECK(combo.disable() == OK);
    VF_CHECK(menu_is_closed(thread));
    SendMessageW(child.value, WM_CHAR, L'x', 0);
    VF_CHECK(combo.text(text) == OK && text.empty());
    VF_CHECK(combo.enable() == OK);

    VF_CHECK(other.set_size({10, 10}) == OK);
    VF_CHECK(window.attach(other) == OK);
    VF_CHECK(combo.focus() == OK);
    VF_CHECK(PostMessageW(child.value, WM_KEYDOWN, VK_F4, 0));
    VF_CHECK(wait_for_popup(thread, child.value) != nullptr);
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
    VF_CHECK(combo.text(text) == OK && text == "replaced");
    VF_CHECK(combo.valid && combo.selections == 3 &&
             combo.edits == before_cancel + 1);
    VF_CHECK(combo.set_text("New") == OK && combo.set_current_index(1) == OK &&
             combo.edits == before_cancel + 1 && combo.selections == 3);
    VF_CHECK(combo.set_items({"Only"}) == OK);
    key(replacement.value, VK_DOWN);
    VF_CHECK(combo.selections == 3 && combo.edits == before_cancel + 1);
    VF_CHECK(window.destruct() == OK);
    return 0;
}
