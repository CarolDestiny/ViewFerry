// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/scroll_view.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    struct Probe final : view_ferry::Control {};
}

int main() {
    using namespace view_ferry;
    MainWindows window;
    ScrollView view;
    Probe content;
    VF_CHECK(view.set_content_size({500, 400}) == ErrorCode::SUCCESS);
    VF_CHECK(view.set_scroll_offset({25, 30}) == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(view) == ErrorCode::SUCCESS);
    VF_CHECK(view.set_size({100, 80}) == ErrorCode::SUCCESS);
    VF_CHECK(view.set_content(content) == ErrorCode::SUCCESS);
    bool has = false;
    VF_CHECK(view.has_content(has) == ErrorCode::SUCCESS && has);
    ControlPosition offset = {};
    VF_CHECK(view.set_scroll_offset({999, 999}) == ErrorCode::SUCCESS &&
             view.scroll_offset(offset) == ErrorCode::SUCCESS && offset.x == 400 &&
             offset.y == 320);
    ControlPosition position = {};
    VF_CHECK(content.position(position) == ErrorCode::SUCCESS &&
             position.x == -400 && position.y == -320);
    VF_CHECK(view.clear_content() == ErrorCode::SUCCESS &&
             view.has_content(has) == ErrorCode::SUCCESS && !has);
    VF_CHECK(window.detach(view) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
