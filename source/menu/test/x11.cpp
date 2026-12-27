// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/menu.hpp>

#include "../../main_windows/test/x11_test_window.hpp"

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    struct ObservedMenu final : Menu {
        std::atomic<unsigned> actions{0};
        std::atomic<MenuActionSource> source{MenuActionSource::MOUSE};
        std::atomic<bool> on_owner{true};
        std::atomic<ErrorCode> updated{ErrorCode::INVALID_STATE};

        ErrorCode on_create() noexcept override {
            ui_thread_ = std::this_thread::get_id();
            return OK;
        }
        void on_action(const MenuAction& action) noexcept override {
            on_owner = on_owner && std::this_thread::get_id() == ui_thread_;
            source = action.source;
            updated = set_checked(action.id, true);
            ++actions;
        }

    private:
        std::thread::id ui_thread_;
    };
}  // namespace

int main() {
    using namespace view_ferry;
    using namespace view_ferry_test;
    struct Container final : Control {
    } container;
    ObservedMenu menu;
    MainWindows window;
    NativeWindow native;
    std::vector<MenuItem> entries(4);
    entries[0].id = "run";
    entries[0].text = "Run";
    entries[1].id = "line";
    entries[1].kind = MenuItemKind::SEPARATOR;
    entries[1].enabled = false;
    entries[2].id = "disabled";
    entries[2].text = "Unavailable";
    entries[2].enabled = false;
    entries[3].id = "exit";
    entries[3].text = "Exit";
    VF_CHECK(menu.set_items(entries) == OK &&
             menu.set_position({10, 10}) == OK &&
             menu.set_size({180, 120}) == OK && window.construct() == OK &&
             window.set_title("X11 menu probe") == OK &&
             container.set_size({176, 160}) == OK &&
             window.attach(container) == OK &&
             window.attach(menu, container) == OK && window.show() == OK &&
             native.ready() &&
             wait_until([&] { return native.find("X11 menu probe"); }));
    Theme theme;
    VF_CHECK(window.theme(theme) == OK && wait_until([&] {
                 return native.has_color(175, 56, theme.surface);
             }));
    VF_CHECK(menu.activate("run", MenuActionSource::AGENT) == OK &&
             menu.actions == 1 && menu.on_owner && menu.updated == OK &&
             menu.source == MenuActionSource::AGENT);
    VF_CHECK(menu.focus() == OK && native.stroke(XK_Home) &&
             native.stroke(XK_Down) && native.stroke(XK_Return) &&
             wait_until([&] { return menu.actions == 2; }) && menu.on_owner &&
             menu.source == MenuActionSource::KEYBOARD);
    VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 70, 20) &&
             native.pointer(XCB_BUTTON_RELEASE, 184, 20) &&
             native.click(70, 80) && native.click(70, 20) &&
             wait_until([&] { return menu.actions >= 3; }) &&
             menu.actions == 3 && menu.source == MenuActionSource::MOUSE);

    std::vector<ObservationChange> changes;
    VF_CHECK(window.observation_changes(0, changes) == OK);
    std::vector<std::string> observed;
    for (const auto& change : changes) {
        if (change.kind == ObservationChangeKind::ACTION) {
            observed.push_back(change.action);
        }
    }
    const std::vector<std::string> expected{"run", "exit", "run"};
    VF_CHECK(observed == expected && window.destruct() == OK);
    return 0;
}
