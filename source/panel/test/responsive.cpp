// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cstdio>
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
    using namespace view_ferry;

    class TextProbe final : public Control {
    public:
        explicit TextProbe(int length) noexcept : length_(length) {}

    private:
        ErrorCode on_measure(int width,
                             ControlSize& size) const noexcept override {
            size = {std::min(width, length_), (1 + (length_ - 1) / width) * 10};
            return ErrorCode::SUCCESS;
        }

        int length_;
    };

    bool bounds(Control& control, LayoutRect expected) noexcept {
        ControlPosition position;
        ControlSize size;
        return control.position(position) == ErrorCode::SUCCESS &&
               control.size(size) == ErrorCode::SUCCESS &&
               position.x == expected.x && position.y == expected.y &&
               size.width == expected.width && size.height == expected.height;
    }
}  // namespace

int main() {
    using namespace view_ferry;
    Panel outer;
    Panel inner;
    TextProbe title(260);
    TextProbe button(30);
    MainWindows window;

    PanelFlowLayout options;
    options.mode = PanelLayoutMode::ROW;
    options.padding = {10, 4, 10, 4};
    options.gap = 10;
    options.collapse_below = 175;
    VF_CHECK(inner.set_flow_layout(options) == ErrorCode::SUCCESS);

    LayoutConstraints flexible;
    flexible.width = layout_stretch();
    LayoutConstraints fixed;
    fixed.width = layout_pixels(90);
    VF_CHECK(inner.add_child(title, flexible) == ErrorCode::SUCCESS);
    VF_CHECK(inner.add_child(button, fixed) == ErrorCode::SUCCESS);

    options = PanelFlowLayout();
    options.mode = PanelLayoutMode::COLUMN;
    options.gap = 0;
    VF_CHECK(outer.set_flow_layout(options) == ErrorCode::SUCCESS);
    VF_CHECK(outer.add_child(inner) == ErrorCode::SUCCESS);
    VF_CHECK(inner.add_child(outer) == ErrorCode::INVALID_ARGUMENT);

    ControlSize preferred;
    VF_CHECK(outer.measure(210, preferred) == ErrorCode::SUCCESS);
    VF_CHECK(preferred.width == 210 && preferred.height == 38);
    VF_CHECK(outer.set_size({210, preferred.height}) == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(outer) == ErrorCode::SUCCESS);
    VF_CHECK(bounds(inner, {0, 0, 210, 38}));
    VF_CHECK(bounds(title, {10, 4, 90, 30}));
    VF_CHECK(bounds(button, {110, 4, 90, 30}));

    VF_CHECK(outer.measure(161, preferred) == ErrorCode::SUCCESS);
    VF_CHECK(preferred.width == 161 && preferred.height == 48);
    VF_CHECK(outer.set_size({161, preferred.height}) == ErrorCode::SUCCESS);
    VF_CHECK(bounds(inner, {0, 0, 161, 48}));
    VF_CHECK(bounds(title, {10, 4, 141, 20}));
    VF_CHECK(bounds(button, {10, 34, 90, 10}));

    // A temporary 1 x 1 client must not keep a stale hit area in the panel.
    VF_CHECK(outer.set_size({1, 1}) == ErrorCode::SUCCESS);
    VF_CHECK(bounds(title, {1, 4, 1, 2600}));
    VF_CHECK(outer.set_size({210, 38}) == ErrorCode::SUCCESS);
    VF_CHECK(bounds(button, {110, 4, 90, 30}));

    // Odd-size Grid tracks divide the whole available width.
    options.mode = PanelLayoutMode::GRID;
    options.gap = 0;
    VF_CHECK(inner.set_flow_layout(options) == ErrorCode::SUCCESS);
    VF_CHECK(inner.set_child_layout(button, flexible) == ErrorCode::SUCCESS);
    VF_CHECK(outer.measure(141, preferred) == ErrorCode::SUCCESS);
    VF_CHECK(preferred.width == 141 && preferred.height == 40);
    VF_CHECK(outer.set_size({141, preferred.height}) == ErrorCode::SUCCESS);
    VF_CHECK(bounds(title, {0, 0, 70, 40}));
    VF_CHECK(bounds(button, {70, 0, 71, 40}));

    // Enforce max width and redistribute the released weighted space.
    options.mode = PanelLayoutMode::ROW;
    VF_CHECK(inner.set_flow_layout(options) == ErrorCode::SUCCESS);
    fixed.width = layout_stretch(2);
    VF_CHECK(inner.set_child_layout(button, fixed) == ErrorCode::SUCCESS);
    VF_CHECK(outer.set_size({99, 80}) == ErrorCode::SUCCESS);
    VF_CHECK(bounds(title, {0, 0, 33, 80}));
    VF_CHECK(bounds(button, {33, 0, 66, 80}));
    flexible.max_width = 23;
    VF_CHECK(inner.set_child_layout(title, flexible) == ErrorCode::SUCCESS);
    VF_CHECK(outer.set_size({100, 120}) == ErrorCode::SUCCESS);
    VF_CHECK(bounds(title, {0, 0, 23, 120}));
    VF_CHECK(bounds(button, {23, 0, 77, 120}));

    // Vertical stretch allocates space beyond each content height, preserving
    // the two unequal natural heights when the viewport just fits.
    options.mode = PanelLayoutMode::COLUMN;
    VF_CHECK(inner.set_flow_layout(options) == ErrorCode::SUCCESS);
    LayoutConstraints vertical;
    vertical.height = layout_stretch();
    VF_CHECK(inner.set_child_layout(title, vertical) == ErrorCode::SUCCESS);
    VF_CHECK(inner.set_child_layout(button, vertical) == ErrorCode::SUCCESS);
    VF_CHECK(outer.measure(100, preferred) == ErrorCode::SUCCESS);
    VF_CHECK(preferred.height == 40);
    VF_CHECK(outer.set_size({100, preferred.height}) == ErrorCode::SUCCESS);
    VF_CHECK(bounds(title, {0, 0, 100, 30}));
    VF_CHECK(bounds(button, {0, 30, 100, 10}));

    // Content sizing wraps inside the declared horizontal anchors.
    options.mode = PanelLayoutMode::CONSTRAINTS;
    VF_CHECK(inner.set_flow_layout(options) == ErrorCode::SUCCESS);
    LayoutConstraints anchored;
    anchored.left = layout_pixels(20);
    anchored.right = layout_percent(20);
    anchored.width = layout_content();
    anchored.height = layout_content();
    VF_CHECK(inner.set_child_layout(title, anchored) == ErrorCode::SUCCESS);
    VF_CHECK(inner.clear_child_layout(button) == ErrorCode::SUCCESS);
    VF_CHECK(outer.measure(100, preferred) == ErrorCode::SUCCESS);
    VF_CHECK(preferred.width == 100 && preferred.height == 50);
    VF_CHECK(outer.set_size({100, preferred.height}) == ErrorCode::SUCCESS);
    VF_CHECK(bounds(title, {20, 0, 60, 50}));

    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
