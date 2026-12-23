// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <vector>

#include <view_ferry/main_windows.hpp>
#include <view_ferry/menu.hpp>

namespace {
    struct TestMenu final : view_ferry::Menu {
        int actions = 0;
        view_ferry::MenuActionSource source = view_ferry::MenuActionSource::MOUSE;
        void on_action(const view_ferry::MenuAction& action) noexcept override {
            ++actions;
            source = action.source;
        }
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
    VF_CHECK(menu.set_items(items) == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS &&
             window.attach(menu) == ErrorCode::SUCCESS && window.show() ==
                 ErrorCode::SUCCESS);
    VF_CHECK(menu.activate("run", MenuActionSource::AGENT) == ErrorCode::SUCCESS &&
             menu.actions == 1 && menu.source == MenuActionSource::AGENT);
    VF_CHECK(window.close() == ErrorCode::SUCCESS &&
             window.wait_closed() == ErrorCode::SUCCESS &&
             menu.activate("run") == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
