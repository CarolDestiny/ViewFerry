// SPDX-License-Identifier: Apache-2.0

#include <cstddef>
#include <view_ferry/panel.hpp>

namespace {
    struct Probe final : view_ferry::Control {};
}

int main() {
    view_ferry::Panel panel;
    Probe child;
    std::size_t count = 0;
    view_ferry::LayoutConstraints constraints;
    constraints.left = view_ferry::layout_pixels(2.0f);
    constraints.top = view_ferry::layout_pixels(3.0f);
    constraints.width = view_ferry::layout_pixels(20.0f);
    constraints.height = view_ferry::layout_pixels(10.0f);
    if (panel.child_count(count) != view_ferry::ErrorCode::SUCCESS || count != 0 ||
        panel.add_child(child, constraints) != view_ferry::ErrorCode::SUCCESS ||
        panel.child_count(count) != view_ferry::ErrorCode::SUCCESS || count != 1 ||
        panel.set_child_layout(child, constraints) != view_ferry::ErrorCode::SUCCESS ||
        panel.remove_child(child) != view_ferry::ErrorCode::SUCCESS ||
        panel.child_count(count) != view_ferry::ErrorCode::SUCCESS || count != 0) {
        return 1;
    }
    return 0;
}
