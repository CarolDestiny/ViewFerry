// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/slider.hpp>

#include "../../main_windows/test/x11_test_window.hpp"

namespace {
    using namespace view_ferry;
    using namespace view_ferry_test;
    constexpr auto OK = ErrorCode::SUCCESS;

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return false;                                                 \
        }                                                                 \
    } while (false)

    bool value_is(const Slider& slider, int expected) {
        return wait_until([&] {
            int value = 0;
            return slider.value(value) == OK && value == expected;
        });
    }

    bool focus_is(const Slider& slider, bool expected = true) {
        return wait_until([&] {
            bool focused = false;
            return slider.is_focused(focused) == OK && focused == expected;
        });
    }

    bool exercise() {
        Slider horizontal, vertical;
        MainWindows window;
        const char title[] = "ViewFerry X11 slider";
        VF_CHECK(window.construct() == OK && window.set_title(title) == OK &&
                 window.set_size(260, 205) == OK);
        VF_CHECK(horizontal.set_position({22, 20}) == OK &&
                 horizontal.set_size({145, 30}) == OK &&
                 horizontal.set_step(7) == OK &&
                 vertical.set_position({188, 22}) == OK &&
                 vertical.set_size({38, 140}) == OK &&
                 vertical.set_orientation(SliderOrientation::VERTICAL) == OK &&
                 window.attach(horizontal) == OK &&
                 window.attach(vertical) == OK && window.show() == OK);
        NativeWindow native;
        VF_CHECK(native.ready() &&
                 wait_until([&] { return native.find(title); }));
        VF_CHECK(wait_until([&] { return native.is_mapped(true); }));
        const auto theme = light_theme();
        VF_CHECK(wait_until([&] {
            return native.has_color(29, 35, theme.accent) &&
                   native.has_color(207, 155, theme.accent);
        }));

        VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 95, 35) &&
                 focus_is(horizontal) && value_is(horizontal, 50));
        VF_CHECK(native.pointer(XCB_MOTION_NOTIFY, 130, 35) &&
                 value_is(horizontal, 77));
        VF_CHECK(native.pointer(XCB_LEAVE_NOTIFY, 270, 35) &&
                 value_is(horizontal, 100));
        VF_CHECK(native.pointer(XCB_MOTION_NOTIFY, -30, 35) &&
                 value_is(horizontal, 0));
        VF_CHECK(native.pointer(XCB_BUTTON_RELEASE, -30, 35));
        VF_CHECK(native.stroke(XK_Right) && value_is(horizontal, 7));
        VF_CHECK(native.stroke(XK_Down) && value_is(horizontal, 0));
        VF_CHECK(native.stroke(XK_End) && value_is(horizontal, 100));
        VF_CHECK(native.stroke(XK_Home) && value_is(horizontal, 0));

        VF_CHECK(native.stroke(XK_Tab) && focus_is(vertical));
        VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 207, 92) &&
                 value_is(vertical, 50));
        VF_CHECK(native.pointer(XCB_MOTION_NOTIFY, 207, 50) &&
                 value_is(vertical, 83));
        VF_CHECK(native.pointer(XCB_LEAVE_NOTIFY, 207, -12) &&
                 value_is(vertical, 100));
        VF_CHECK(native.pointer(XCB_MOTION_NOTIFY, 207, 240) &&
                 value_is(vertical, 0));
        VF_CHECK(native.pointer(XCB_BUTTON_RELEASE, 207, 240));
        VF_CHECK(native.stroke(XK_Up) && value_is(vertical, 1));
        VF_CHECK(native.stroke(XK_Left) && value_is(vertical, 0));

        VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 95, 35) &&
                 value_is(horizontal, 50));
        VF_CHECK(horizontal.hide() == OK && focus_is(horizontal, false));
        VF_CHECK(native.pointer(XCB_MOTION_NOTIFY, 270, 35) &&
                 native.pointer(XCB_BUTTON_RELEASE, 270, 35) &&
                 native.stroke(XK_Tab) && focus_is(vertical));
        VF_CHECK(value_is(horizontal, 50) && horizontal.show() == OK);

        VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 207, 92) &&
                 value_is(vertical, 50));
        VF_CHECK(vertical.disable() == OK && focus_is(vertical, false));
        VF_CHECK(native.pointer(XCB_MOTION_NOTIFY, 207, -12) &&
                 native.pointer(XCB_BUTTON_RELEASE, 207, -12) &&
                 native.stroke(XK_Tab) && focus_is(horizontal));
        VF_CHECK(value_is(vertical, 50));
        VF_CHECK(native.request_close() && window.wait_closed() == OK &&
                 !native.exists() && window.destruct() == OK);
        return true;
    }
}  // namespace

int main() { return exercise() ? 0 : 1; }
