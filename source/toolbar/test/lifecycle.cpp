// SPDX-License-Identifier: Apache-2.0

#include <cstdio>

#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/toolbar.hpp>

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
    Toolbar toolbar;
    Label label;
    LayoutConstraints constraints;
    constraints.left = layout_pixels(8.0f);
    constraints.top = layout_pixels(4.0f);
    constraints.width = layout_pixels(100.0f);
    constraints.height = layout_pixels(28.0f);
    VF_CHECK(toolbar.add_item(label, constraints) == ErrorCode::SUCCESS);
    std::size_t count = 0;
    VF_CHECK(toolbar.item_count(count) == ErrorCode::SUCCESS && count == 1);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(toolbar) == ErrorCode::SUCCESS);
    bool attached = false;
    VF_CHECK(label.is_attached(attached) == ErrorCode::SUCCESS && attached);
    VF_CHECK(toolbar.relayout() == ErrorCode::SUCCESS);
    VF_CHECK(toolbar.remove_item(label) == ErrorCode::SUCCESS);
    VF_CHECK(toolbar.item_count(count) == ErrorCode::SUCCESS && count == 0);
    VF_CHECK(window.detach(toolbar) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
