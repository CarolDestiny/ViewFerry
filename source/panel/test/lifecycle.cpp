// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/panel.hpp>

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
    Panel panel;
    Label label;
    LayoutConstraints constraints;
    constraints.left = layout_pixels(12.0f);
    constraints.top = layout_pixels(14.0f);
    constraints.width = layout_pixels(100.0f);
    constraints.height = layout_pixels(26.0f);
    VF_CHECK(panel.add_child(label, constraints) == ErrorCode::SUCCESS);
    std::size_t count = 0;
    VF_CHECK(panel.child_count(count) == ErrorCode::SUCCESS && count == 1);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(panel) == ErrorCode::SUCCESS);
    VF_CHECK(panel.child_count(count) == ErrorCode::SUCCESS && count == 1);
    bool attached = false;
    VF_CHECK(label.is_attached(attached) == ErrorCode::SUCCESS && attached);
    VF_CHECK(panel.relayout() == ErrorCode::SUCCESS);
    VF_CHECK(panel.remove_child(label) == ErrorCode::SUCCESS);
    VF_CHECK(panel.child_count(count) == ErrorCode::SUCCESS && count == 0);
    VF_CHECK(window.detach(panel) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
