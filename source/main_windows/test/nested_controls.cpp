// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    struct Probe final : view_ferry::Control {};
}  // namespace

int main() {
    using namespace view_ferry;
    Probe child;
    Probe parent;
    MainWindows window;
    ObservationSnapshot snapshot;

    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(child, parent) == ErrorCode::INVALID_STATE);
    VF_CHECK(window.attach(parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(child, parent) == ErrorCode::SUCCESS);
    VF_CHECK(
        window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
        snapshot.controls.size() == 2 && snapshot.controls[0].identity == 1 &&
        snapshot.controls[0].parent == OBSERVATION_ROOT &&
        snapshot.controls[1].identity == 2 && snapshot.controls[1].parent == 1);
    LayoutConstraints parent_layout;
    parent_layout.left = layout_pixels(10.0f);
    parent_layout.top = layout_pixels(20.0f);
    parent_layout.width = layout_pixels(120.0f);
    parent_layout.height = layout_pixels(60.0f);
    VF_CHECK(window.set_layout(parent, parent_layout) == ErrorCode::SUCCESS);
    ControlPosition parent_position = {};
    ControlSize parent_size = {};
    VF_CHECK(parent.position(parent_position) == ErrorCode::SUCCESS &&
             parent_position.x == 10 && parent_position.y == 20 &&
             parent.size(parent_size) == ErrorCode::SUCCESS &&
             parent_size.width == 120 && parent_size.height == 60);
    LayoutConstraints child_layout;
    child_layout.right = layout_pixels(5.0f);
    child_layout.bottom = layout_pixels(5.0f);
    child_layout.width = layout_pixels(30.0f);
    child_layout.height = layout_pixels(20.0f);
    VF_CHECK(window.set_layout(child, child_layout) == ErrorCode::SUCCESS);
    VF_CHECK(window.relayout() == ErrorCode::SUCCESS);
    ControlPosition child_position = {};
    ControlSize child_size = {};
    VF_CHECK(child.position(child_position) == ErrorCode::SUCCESS &&
             child_position.x == 85 && child_position.y == 35 &&
             child.size(child_size) == ErrorCode::SUCCESS &&
             child_size.width == 30 && child_size.height == 20);
    parent_layout.width = layout_percent(50.0f);
    VF_CHECK(window.set_layout(parent, parent_layout) == ErrorCode::SUCCESS);
    VF_CHECK(parent.size(parent_size) == ErrorCode::SUCCESS);
    const auto before_resize = parent_size.width;
    VF_CHECK(window.set_size(800, 600) == ErrorCode::SUCCESS);
    VF_CHECK(parent.size(parent_size) == ErrorCode::SUCCESS &&
             parent_size.width > before_resize);
    VF_CHECK(child.position(child_position) == ErrorCode::SUCCESS &&
             child_position.x == parent_size.width - 35);
    VF_CHECK(window.clear_layout(parent) == ErrorCode::SUCCESS);
    VF_CHECK(parent.set_size({300, 40}) == ErrorCode::SUCCESS);
    child_layout.left = layout_pixels(100.0f);
    child_layout.right = layout_pixels(100.0f);
    child_layout.width = layout_auto();
    VF_CHECK(window.set_layout(child, child_layout) == ErrorCode::SUCCESS);
    VF_CHECK(child.size(child_size) == ErrorCode::SUCCESS &&
             child_size.width == 100);
    VF_CHECK(parent.set_size({150, 40}) == ErrorCode::SUCCESS);
    VF_CHECK(window.relayout() == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(child.size(child_size) == ErrorCode::SUCCESS &&
             child_size.width == 100);
    VF_CHECK(window.clear_layout(child) == ErrorCode::SUCCESS);
    VF_CHECK(window.set_size(700, 500) == ErrorCode::SUCCESS);
    VF_CHECK(parent.size(parent_size) == ErrorCode::SUCCESS &&
             parent_size.width == 150 && parent_size.height == 40);
    VF_CHECK(window.detach(parent) == ErrorCode::INVALID_STATE);
    VF_CHECK(window.detach(child) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(child) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
