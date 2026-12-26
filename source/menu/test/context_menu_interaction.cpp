// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <view_ferry/context_menu.hpp>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::fflush(stderr);                                          \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;

    constexpr auto OK = ErrorCode::SUCCESS;

    std::vector<MenuItem> make_items() {
        MenuItem first;
        first.id = "selected";
        first.text = "Caf\xc3\xa9 & tea";
        first.checked = true;

        MenuItem separator;
        separator.id = "separator";
        separator.kind = MenuItemKind::SEPARATOR;
        separator.enabled = false;

        MenuItem disabled;
        disabled.id = "disabled";
        disabled.text = "Unavailable";
        disabled.enabled = false;

        MenuItem last;
        last.id = "last";
        last.text = "Other action";
        return {first, separator, disabled, last};
    }

    class Anchor : public Control {
    public:
        const std::vector<MenuItem> items = make_items();
        std::atomic<unsigned> completed{0};
        ErrorCode status = ErrorCode::INVALID_STATE;
        std::string selected = "previous";

    protected:
        void on_mouse_up(const MouseEvent& event) noexcept override {
            if (event.button == MouseButton::RIGHT) {
                open(event.position);
            }
        }

        void on_key_down(const KeyEvent& event) noexcept override {
            if (!event.repeat && event.key == VK_APPS) {
                open({12, 12});
            }
        }

    private:
        void open(ControlPosition position) noexcept {
            status = ContextMenu::show(*this, position, items, selected);
            ++completed;
        }
    };

    template <typename Predicate>
    void wait_until(Predicate condition) {
        const auto start = GetTickCount();
        while (!condition()) {
            VF_CHECK(GetTickCount() - start < 2500);
            Sleep(5);
        }
    }

    BOOL CALLBACK find_popup(HWND window, LPARAM parameter) noexcept {
        wchar_t name[16] = {};
        if (GetClassNameW(window, name, 16) && lstrcmpW(name, L"#32768") == 0 &&
            IsWindowVisible(window)) {
            *reinterpret_cast<HWND*>(parameter) = window;
            return FALSE;
        }
        return TRUE;
    }

    HWND wait_for_popup(DWORD thread) {
        HWND popup = nullptr;
        wait_until([&] {
            GUITHREADINFO info = {};
            info.cbSize = sizeof(info);
            VF_CHECK(GetGUIThreadInfo(thread, &info));
            EnumThreadWindows(thread, find_popup,
                              reinterpret_cast<LPARAM>(&popup));
            return popup && (info.flags & GUI_INMENUMODE) != 0;
        });
        return popup;
    }

    HMENU get_menu(HWND popup) {
        MENUBARINFO info = {};
        info.cbSize = sizeof(info);
        VF_CHECK(GetMenuBarInfo(popup, OBJID_CLIENT, 0, &info));
        return info.hMenu;
    }

    int highlighted(HMENU menu) {
        const int count = GetMenuItemCount(menu);
        VF_CHECK(count > 0);
        for (int i = 0; i < count; ++i) {
            const auto flags = GetMenuState(menu, i, MF_BYPOSITION);
            VF_CHECK(flags != static_cast<UINT>(-1));
            if (flags & MF_HILITE) {
                return i;
            }
        }
        return -1;
    }

    void key(HWND window, WPARAM value) {
        VF_CHECK(PostMessageW(window, WM_KEYDOWN, value, 1));
    }
}  // namespace

int main() {
    Anchor anchor;
    MainWindows window;
    const auto title = std::wstring(L"ViewFerry context menu test ") +
                       std::to_wstring(GetCurrentProcessId());
    VF_CHECK(window.construct() == OK);
    VF_CHECK(window.set_title(std::string(title.begin(), title.end())) == OK);
    VF_CHECK(anchor.set_position({24, 18}) == OK);
    VF_CHECK(anchor.set_size({160, 90}) == OK);
    VF_CHECK(window.attach(anchor) == OK);
    VF_CHECK(window.show() == OK && anchor.focus() == OK);

    const auto top = FindWindowW(L"ViewFerry.MainWindows", title.c_str());
    VF_CHECK(top);
    const auto child = GetWindow(top, GW_CHILD);
    VF_CHECK(child);
    const auto thread = GetWindowThreadProcessId(child, nullptr);
    unsigned expected = 0;
    const auto wait_for_result = [&](const char* id) {
        ++expected;
        wait_until([&] { return anchor.completed.load() == expected; });
        VF_CHECK(anchor.status == OK && anchor.selected == id);
    };

    const auto click = [&] {
        VF_CHECK(PostMessageW(child, WM_RBUTTONDOWN, MK_RBUTTON,
                              MAKELPARAM(20, 21)));
        VF_CHECK(PostMessageW(child, WM_RBUTTONUP, 0, MAKELPARAM(20, 21)));
    };

    click();
    const auto popup = wait_for_popup(thread);
    const auto menu = get_menu(popup);
    VF_CHECK(GetMenuItemCount(menu) == 4);
    VF_CHECK(GetMenuState(menu, 0, MF_BYPOSITION) & MF_CHECKED);
    VF_CHECK(GetMenuState(menu, 1, MF_BYPOSITION) & MF_SEPARATOR);
    VF_CHECK(GetMenuState(menu, 2, MF_BYPOSITION) & MF_GRAYED);
    wchar_t label[64] = {};
    VF_CHECK(GetMenuStringW(menu, 0, label, 64, MF_BYPOSITION) > 0);
    VF_CHECK(lstrcmpW(label, L"Caf\x00e9 && tea") == 0);

    // Worker requests still complete while the Win32 menu is tracking.
    std::string selected = "unchanged";
    VF_CHECK(ContextMenu::show(anchor, {0, 0}, anchor.items, selected) ==
             ErrorCode::INVALID_STATE);
    VF_CHECK(selected == "unchanged");
    std::string current_title;
    VF_CHECK(window.title(current_title) == OK);
    VF_CHECK(current_title == std::string(title.begin(), title.end()));

    int row = highlighted(menu);
    for (int i = 0; i < 4 && row != 0; ++i) {
        const auto previous = row;
        key(child, VK_DOWN);
        wait_until([&] {
            row = highlighted(menu);
            return row >= 0 && row != previous;
        });
    }
    VF_CHECK(row == 0);
    key(child, VK_RETURN);
    wait_for_result("selected");

    key(child, VK_APPS);
    wait_for_popup(thread);
    key(child, VK_ESCAPE);
    wait_for_result("");

    click();
    wait_for_popup(thread);
    VF_CHECK(anchor.disable() == OK);
    wait_for_result("");
    VF_CHECK(anchor.enable() == OK);

    click();
    wait_for_popup(thread);
    VF_CHECK(window.hide() == OK);
    wait_for_result("");
    VF_CHECK(window.show() == OK);

    click();
    wait_for_popup(thread);
    VF_CHECK(window.close() == ErrorCode::INVALID_STATE);
    wait_for_result("");
    VF_CHECK(window.close() == OK);
    VF_CHECK(window.wait_closed() == OK);
    VF_CHECK(window.destruct() == OK);
    return 0;
}
