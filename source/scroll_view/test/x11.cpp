// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/panel.hpp>
#include <view_ferry/scroll_view.hpp>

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

    struct Content final : Panel {
        void on_draw(const ControlDrawEvent& event) noexcept override {
            (void)event.context.fill_rect(
                {0, 0, event.size.width, event.size.height}, {255, 0, 0, 255});
        }
    };

    bool y_offset(ScrollView& view, int expected) noexcept {
        ControlPosition offset{};
        return view.scroll_offset(offset) == OK && offset.y == expected;
    }
}  // namespace

int main() {
    using namespace view_ferry;
    using namespace view_ferry_test;
    Button first, last;
    Content content;
    ScrollView view;
    MainWindows window;
    NativeWindow native;
    LayoutConstraints item;
    item.left = layout_pixels(16);
    item.top = layout_pixels(12);
    item.width = layout_pixels(90);
    item.height = layout_pixels(28);
    VF_CHECK(content.add_child(first, item) == OK);
    item.top = layout_pixels(310);
    VF_CHECK(content.add_child(last, item) == OK &&
             view.set_position({10, 10}) == OK &&
             view.set_size({160, 120}) == OK &&
             view.set_content_size({260, 360}) == OK &&
             view.set_vertical_scrollbar(true) == OK &&
             view.set_content(content) == OK && window.construct() == OK &&
             window.set_title("X11 scroll probe") == OK &&
             window.attach(view) == OK && window.show() == OK);
    Theme theme;
    VF_CHECK(window.theme(theme) == OK && native.ready() &&
             wait_until([&] { return native.find("X11 scroll probe"); }) &&
             wait_until([&] { return native.has_color(145, 80, 0xff0000); }) &&
             native.has_color(159, 80, theme.background));
    VF_CHECK(native.wheel(100, 76, -120) &&
             wait_until([&] { return y_offset(view, 48); }));

    VF_CHECK(view.set_scroll_offset({0, 0}) == OK && first.focus() == OK);
    VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 164, 24) &&
             native.pointer(XCB_MOTION_NOTIFY, 192, 172) &&
             native.pointer(XCB_BUTTON_RELEASE, 192, 172) &&
             wait_until([&] { return y_offset(view, 240); }));
    bool focused = false;
    VF_CHECK(first.is_focused(focused) == OK && focused);
    VF_CHECK(view.set_scroll_offset({0, 0}) == OK && native.stroke(XK_Tab) &&
             wait_until([&] { return y_offset(view, 218); }) &&
             last.is_focused(focused) == OK && focused);
    VF_CHECK(window.destruct() == OK);

    Content nested_content;
    ScrollView inner, outer;
    Panel outer_content;
    MainWindows nested_window;
    LayoutConstraints inner_bounds;
    inner_bounds.left = layout_pixels(12);
    inner_bounds.top = layout_pixels(16);
    inner_bounds.width = layout_pixels(130);
    inner_bounds.height = layout_pixels(100);
    VF_CHECK(inner.set_content_size({130, 220}) == OK &&
             inner.set_content(nested_content) == OK &&
             outer_content.add_child(inner, inner_bounds) == OK &&
             outer.set_size({160, 140}) == OK &&
             outer.set_content_size({170, 360}) == OK &&
             outer.set_content(outer_content) == OK &&
             nested_window.construct() == OK &&
             nested_window.set_title("X11 nested scroll probe") == OK &&
             nested_window.attach(outer) == OK && nested_window.show() == OK &&
             inner.set_scroll_offset({0, 120}) == OK);
    VF_CHECK(wait_until([&] { return native.find("X11 nested scroll probe"); }) &&
             native.wheel(55, 55, -120) &&
             wait_until([&] { return y_offset(outer, 48); }) &&
             y_offset(inner, 120));
    VF_CHECK(nested_window.destruct() == OK);
    return 0;
}
