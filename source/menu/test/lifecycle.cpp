// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <vector>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/menu.hpp>

namespace {
    struct TestMenu final : view_ferry::Menu {
        std::atomic<int> actions{0};
        std::atomic<view_ferry::MenuActionSource> source{
            view_ferry::MenuActionSource::MOUSE};
        std::atomic<view_ferry::ErrorCode> updated{
            view_ferry::ErrorCode::INVALID_STATE};
        HWND native = nullptr;
        void on_action(const view_ferry::MenuAction& action) noexcept override {
            ++actions;
            source = action.source;
            updated = set_checked(action.id, true);
        }
        void on_focus_gained() noexcept override { native = GetFocus(); }
    };
}

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;
    MainWindows window;
    TestMenu menu;
    MenuItem run;
    run.id = "run";
    run.text = "Run";
    std::vector<MenuItem> items;
    items.push_back(run);
    MenuItem line;
    line.id = "line";
    line.kind = MenuItemKind::SEPARATOR;
    line.enabled = false;
    items.push_back(line);
    MenuItem inactive;
    inactive.id = "inactive";
    inactive.text = "Unavailable";
    inactive.enabled = false;
    items.push_back(inactive);
    MenuItem end;
    end.id = "end";
    end.text = "Exit";
    items.push_back(end);
    VF_CHECK(menu.set_items(items) == ErrorCode::SUCCESS);
    VF_CHECK(menu.set_size({180, 120}) == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS &&
             window.attach(menu) == ErrorCode::SUCCESS && window.show() ==
                 ErrorCode::SUCCESS);
    VF_CHECK(menu.activate("run", MenuActionSource::AGENT) == ErrorCode::SUCCESS &&
             menu.actions == 1 && menu.source == MenuActionSource::AGENT);
    VF_CHECK(menu.focus() == ErrorCode::SUCCESS && menu.native);
    SendMessageW(menu.native, WM_KEYDOWN, VK_HOME, 0);
    SendMessageW(menu.native, WM_KEYDOWN, VK_DOWN, 0);
    SendMessageW(menu.native, WM_KEYDOWN, VK_RETURN, 0);
    SendMessageW(menu.native, WM_KEYDOWN, VK_RETURN, 1L << 30);
    SendMessageW(menu.native, WM_KEYUP, VK_RETURN, 0);
    VF_CHECK(menu.actions == 2 && menu.source == MenuActionSource::KEYBOARD);
    SendMessageW(menu.native, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(6, 12));
    SendMessageW(menu.native, WM_CANCELMODE, 0, 0);
    SendMessageW(menu.native, WM_LBUTTONUP, 0, MAKELPARAM(6, 12));
    VF_CHECK(menu.actions == 2);
    SendMessageW(menu.native, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(6, 72));
    SendMessageW(menu.native, WM_LBUTTONUP, 0, MAKELPARAM(6, 72));
    VF_CHECK(menu.actions == 2);
    SendMessageW(menu.native, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(6, 12));
    SendMessageW(menu.native, WM_LBUTTONUP, 0, MAKELPARAM(6, 12));
    VF_CHECK(menu.actions == 3 && menu.source == MenuActionSource::MOUSE);
    VF_CHECK(menu.disable() == ErrorCode::SUCCESS);
    VF_CHECK(menu.activate("run") == ErrorCode::INVALID_STATE);
    VF_CHECK(menu.enable() == ErrorCode::SUCCESS);
    VF_CHECK(window.close() == ErrorCode::SUCCESS &&
             window.wait_closed() == ErrorCode::SUCCESS &&
             menu.activate("run") == ErrorCode::SUCCESS &&
             menu.updated == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
