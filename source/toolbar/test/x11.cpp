// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/toolbar.hpp>

#include "../../main_windows/test/x11_test_window.hpp"

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;
    using namespace view_ferry_test;
    constexpr auto OK = ErrorCode::SUCCESS;
    Button button;
    Toolbar bar;
    MainWindows window;
    NativeWindow native;
    LayoutConstraints item;
    item.left = layout_pixels(8);
    item.top = layout_pixels(4);
    item.width = layout_pixels(92);
    item.height = layout_pixels(24);
    VF_CHECK(bar.add_item(button, item) == OK &&
             bar.set_position({10, 12}) == OK &&
             bar.set_size({180, 32}) == OK && window.construct() == OK &&
             window.set_title("X11 toolbar probe") == OK &&
             window.attach(bar) == OK && window.show() == OK);
    Theme theme;
    VF_CHECK(
        window.theme(theme) == OK && native.ready() &&
        wait_until([&] { return native.find("X11 toolbar probe"); }) &&
        wait_until([&] { return native.has_color(160, 27, theme.surface); }) &&
        native.has_color(160, 43, theme.border));
    VF_CHECK(native.stroke(XK_Tab) && wait_until([&] {
                 bool focused = false;
                 return button.is_focused(focused) == OK && focused;
             }));
    VF_CHECK(window.destruct() == OK);
    return 0;
}
