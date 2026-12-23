// SPDX-License-Identifier: Apache-2.0

#include <cstddef>
#include <view_ferry/toolbar.hpp>

namespace {
    struct Probe final : view_ferry::Control {};
}

int main() {
    using namespace view_ferry;
    Toolbar toolbar;
    Probe item;
    LayoutConstraints constraints;
    constraints.left = layout_pixels(4.0f);
    constraints.top = layout_pixels(2.0f);
    constraints.width = layout_pixels(40.0f);
    constraints.height = layout_pixels(24.0f);
    std::size_t count = 0;
    if (toolbar.item_count(count) != ErrorCode::SUCCESS || count != 0 ||
        toolbar.add_item(item, constraints) != ErrorCode::SUCCESS ||
        toolbar.item_count(count) != ErrorCode::SUCCESS || count != 1 ||
        toolbar.set_item_layout(item, constraints) != ErrorCode::SUCCESS ||
        toolbar.remove_item(item) != ErrorCode::SUCCESS ||
        toolbar.item_count(count) != ErrorCode::SUCCESS || count != 0) {
        return 1;
    }
    return 0;
}
