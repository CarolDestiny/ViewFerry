// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/scroll_view.hpp>

namespace {
    struct CustomView final : view_ferry::ScrollView {};
}  // namespace

int main() {
    using namespace view_ferry;
    ScrollView view;
    CustomView custom;
    if (custom.set_vertical_scrollbar(true) != ErrorCode::INVALID_STATE) {
        return 4;
    }
    if (view.set_content(view) != ErrorCode::INVALID_ARGUMENT ||
        view.set_auto_size(true) != ErrorCode::SUCCESS) {
        return 3;
    }
    ControlSize size = {-1, 10};
    ControlPosition offset = {9, 9};
    bool has = true;
    if (view.set_content_size({100, 80}) != ErrorCode::SUCCESS ||
        view.content_size(size) != ErrorCode::SUCCESS || size.width != 100 ||
        size.height != 80 ||
        view.set_scroll_offset({200, 200}) != ErrorCode::SUCCESS ||
        view.scroll_offset(offset) != ErrorCode::SUCCESS || offset.x != 99 ||
        offset.y != 79 || view.has_content(has) != ErrorCode::SUCCESS || has) {
        return 1;
    }
    if (view.set_content_size({-1, 2}) != ErrorCode::INVALID_ARGUMENT ||
        view.content_size(size) != ErrorCode::SUCCESS || size.width != 100 ||
        size.height != 80) {
        return 2;
    }
    return 0;
}
