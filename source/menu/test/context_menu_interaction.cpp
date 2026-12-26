// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>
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
    constexpr LPARAM KEY_DOWN = 1;
    constexpr LPARAM KEY_REPEAT = static_cast<LPARAM>(0x40000001u);
    constexpr LPARAM KEY_UP = static_cast<LPARAM>(0xc0000001u);
    constexpr WPARAM BARRIER_KEY = VK_F8;
    constexpr ControlPosition RIGHT_CLICK = {20, 21};
    constexpr ControlPosition CONTEXT_CLICK = {34, 32};
    constexpr ControlPosition KEYBOARD_ORIGIN = {0, 0};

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
        std::atomic<unsigned> barrier{0};

        bool matches(const char* id, ControlPosition position,
                     bool keyboard) noexcept {
            std::lock_guard<std::mutex> lock(result_mutex_);
            return status_ == OK && selected_ == id &&
                   last_position_.x == position.x &&
                   last_position_.y == position.y && from_keyboard_ == keyboard;
        }

    protected:
        bool on_context_menu(const ContextMenuEvent& event) noexcept override {
            const auto origin =
                event.keyboard ? ControlPosition{12, 12} : event.position;
            std::string selected;
            const auto status =
                ContextMenu::show(*this, origin, items, selected);
            std::lock_guard<std::mutex> lock(result_mutex_);
            status_ = status;
            selected_.swap(selected);
            last_position_ = event.position;
            from_keyboard_ = event.keyboard;
            ++completed;
            return true;
        }

        void on_key_up(const KeyEvent& event) noexcept override {
            if (event.key == BARRIER_KEY) {
                ++barrier;
            }
        }

    private:
        std::mutex result_mutex_;
        ErrorCode status_ = ErrorCode::INVALID_STATE;
        std::string selected_;
        ControlPosition last_position_ = {};
        bool from_keyboard_ = false;
    };

    template <typename Predicate>
    void wait_until(const char* step, Predicate condition) {
        const auto start = GetTickCount();
        while (!condition()) {
            if (GetTickCount() - start >= 2500) {
                std::fprintf(stderr, "Timed out waiting for %s\n", step);
                std::fflush(stderr);
                std::_Exit(1);
            }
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

    HWND wait_for_popup(DWORD thread, const char* route = "native popup") {
        HWND popup = nullptr;
        wait_until(route, [&] {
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

    void key_down(HWND window, WPARAM value, bool system = false,
                  bool repeat = false) {
        const auto message = system ? WM_SYSKEYDOWN : WM_KEYDOWN;
        VF_CHECK(PostMessageW(window, message, value,
                              repeat ? KEY_REPEAT : KEY_DOWN));
    }

    void key_up(HWND window, WPARAM value, bool system = false) {
        const auto message = system ? WM_SYSKEYUP : WM_KEYUP;
        VF_CHECK(PostMessageW(window, message, value, KEY_UP));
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
    const auto wait_for_result = [&](const char* id, ControlPosition position,
                                     bool keyboard) {
        ++expected;
        wait_until("callback result",
                   [&] { return anchor.completed.load() == expected; });
        VF_CHECK(anchor.matches(id, position, keyboard));
    };
    const auto wait_for_idle = [&](const char* step) {
        const auto target = anchor.barrier.load() + 1;
        // The posted key-up is processed after the preceding input. A
        // spurious popup would take the menu loop or consume this key-up.
        key_down(child, BARRIER_KEY);
        key_up(child, BARRIER_KEY);
        wait_until(step, [&] { return anchor.barrier.load() == target; });
        GUITHREADINFO info = {};
        info.cbSize = sizeof(info);
        VF_CHECK(GetGUIThreadInfo(thread, &info));
        VF_CHECK((info.flags & GUI_INMENUMODE) == 0);
        VF_CHECK(anchor.completed.load() == expected);
    };
    const auto cancel_menu = [&](const char* route, ControlPosition position,
                                 bool keyboard) {
        wait_for_popup(thread, route);
        key_down(child, VK_ESCAPE);
        wait_for_result("", position, keyboard);
        key_up(child, VK_ESCAPE);
    };
    const auto click = [&] {
        const auto coordinates = MAKELPARAM(RIGHT_CLICK.x, RIGHT_CLICK.y);
        VF_CHECK(PostMessageW(child, WM_RBUTTONDOWN, MK_RBUTTON, coordinates));
        VF_CHECK(PostMessageW(child, WM_RBUTTONUP, 0, coordinates));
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
        key_down(child, VK_DOWN);
        key_up(child, VK_DOWN);
        wait_until("menu highlight", [&] {
            row = highlighted(menu);
            return row >= 0 && row != previous;
        });
    }
    VF_CHECK(row == 0);
    key_down(child, VK_RETURN);
    wait_for_result("selected", RIGHT_CLICK, false);
    key_up(child, VK_RETURN);
    wait_for_idle("input barrier after right click");

    key_down(child, VK_APPS);
    cancel_menu("VK_APPS popup", KEYBOARD_ORIGIN, true);
    key_up(child, VK_APPS);
    wait_for_idle("input barrier after VK_APPS");

    for (bool system : {false, true}) {
        key_down(child, VK_SHIFT);
        key_down(child, VK_F10, system);
        cancel_menu(system ? "system Shift+F10 popup" : "Shift+F10 popup",
                    KEYBOARD_ORIGIN, true);
        key_up(child, VK_F10, system);
        key_up(child, VK_SHIFT);
        wait_for_idle("input barrier after Shift+F10");
    }

    const auto origin = reinterpret_cast<WPARAM>(child);
    VF_CHECK(PostMessageW(child, WM_CONTEXTMENU, origin, -1));
    cancel_menu("keyboard WM_CONTEXTMENU popup", KEYBOARD_ORIGIN, true);
    wait_for_idle("input barrier after keyboard WM_CONTEXTMENU");

    POINT screen = {CONTEXT_CLICK.x, CONTEXT_CLICK.y};
    VF_CHECK(ClientToScreen(child, &screen));
    VF_CHECK(PostMessageW(child, WM_CONTEXTMENU, origin,
                          MAKELPARAM(screen.x, screen.y)));
    cancel_menu("pointer WM_CONTEXTMENU popup", CONTEXT_CLICK, false);
    wait_for_idle("input barrier after pointer WM_CONTEXTMENU");

    key_down(child, VK_APPS, false, true);
    key_up(child, VK_APPS);
    wait_for_idle("input barrier after repeated VK_APPS");
    for (bool system : {false, true}) {
        key_down(child, VK_F10, system);
        key_up(child, VK_F10, system);
        if (system) {
            // DefWindowProc may activate the top-level system menu for
            // unmodified F10. Leave it before testing the next key. If this
            // key opened the control menu, its cancelled callback still
            // changes the completion count and fails the idle check.
            VF_CHECK(PostMessageW(top, WM_CANCELMODE, 0, 0));
        }
        wait_for_idle(system ? "input barrier after plain system F10"
                             : "input barrier after plain F10");

        key_down(child, VK_SHIFT);
        key_down(child, VK_F10, system, true);
        key_up(child, VK_F10, system);
        key_up(child, VK_SHIFT);
        wait_for_idle("input barrier after repeated Shift+F10");
    }

    click();
    wait_for_popup(thread);
    VF_CHECK(anchor.disable() == OK);
    wait_for_result("", RIGHT_CLICK, false);
    VF_CHECK(anchor.enable() == OK);

    click();
    wait_for_popup(thread);
    VF_CHECK(window.hide() == OK);
    wait_for_result("", RIGHT_CLICK, false);
    VF_CHECK(window.show() == OK);

    click();
    wait_for_popup(thread);
    VF_CHECK(window.close() == ErrorCode::INVALID_STATE);
    wait_for_result("", RIGHT_CLICK, false);
    VF_CHECK(window.close() == OK);
    VF_CHECK(window.wait_closed() == OK);
    VF_CHECK(window.destruct() == OK);
    return 0;
}
