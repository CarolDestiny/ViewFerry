// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <cstring>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/toggle_switch.hpp>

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

    struct Toggle final : ToggleSwitch {
        std::atomic<unsigned> edits{0};

        void on_toggled(bool) noexcept override { ++edits; }
    };

    bool checked_is(const Toggle& toggle, bool expected, unsigned edits) {
        return wait_until([&] {
            bool checked = false;
            return toggle.is_checked(checked) == OK && checked == expected &&
                   toggle.edits.load() == edits;
        });
    }

    bool focus_is(const Toggle& toggle, bool expected = true) {
        return wait_until([&] {
            bool focused = false;
            return toggle.is_focused(focused) == OK && focused == expected;
        });
    }

    bool lose_focus(NativeWindow& window) noexcept {
        xcb_focus_out_event_t event = {};
        event.response_type = XCB_FOCUS_OUT;
        event.event = window.id();
        event.mode = XCB_NOTIFY_MODE_NORMAL;
        event.detail = XCB_NOTIFY_DETAIL_NONLINEAR;
        char wire[32] = {};
        static_assert(sizeof(event) <= sizeof(wire), "Wire event size");
        std::memcpy(wire, &event, sizeof(event));
        return !Reply<xcb_generic_error_t>(xcb_request_check(
            window.connection(),
            xcb_send_event_checked(window.connection(), 0, window.id(),
                                   XCB_EVENT_MASK_FOCUS_CHANGE, wire)));
    }

    bool exercise() {
        Toggle toggle, next;
        MainWindows window;
        const char title[] = "ViewFerry X11 toggle";
        VF_CHECK(window.construct() == OK && window.set_title(title) == OK &&
                 window.set_size(200, 125) == OK);
        VF_CHECK(toggle.set_position({20, 18}) == OK &&
                 toggle.set_size({84, 34}) == OK &&
                 next.set_position({108, 18}) == OK &&
                 next.set_size({84, 34}) == OK && window.attach(toggle) == OK &&
                 window.attach(next) == OK && window.show() == OK);
        NativeWindow native;
        const auto theme = light_theme();
        VF_CHECK(native.ready() &&
                 wait_until([&] { return native.find(title); }));
        VF_CHECK(wait_until([&] { return native.is_mapped(true); }));
        VF_CHECK(
            wait_until([&] { return native.has_color(70, 35, theme.track); }));
        VF_CHECK(native.stroke(XK_Tab) && focus_is(toggle));
        VF_CHECK(native.stroke(XK_space) && checked_is(toggle, true, 1));
        VF_CHECK(
            wait_until([&] { return native.has_color(59, 35, theme.accent); }));
        VF_CHECK(native.stroke(XK_Return) && checked_is(toggle, false, 2));

        // Cancel the held key before its release arrives.
        VF_CHECK(native.key(XCB_KEY_PRESS, XK_space) && lose_focus(native) &&
                 focus_is(toggle, false));
        VF_CHECK(native.key(XCB_KEY_RELEASE, XK_space) &&
                 native.stroke(XK_Tab) && focus_is(toggle));
        VF_CHECK(checked_is(toggle, false, 2));

        VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 60, 35) &&
                 native.pointer(XCB_MOTION_NOTIFY, 188, 89) &&
                 native.pointer(XCB_BUTTON_RELEASE, 188, 89) &&
                 native.stroke(XK_Tab) && focus_is(next));
        VF_CHECK(checked_is(toggle, false, 2));
        VF_CHECK(native.click(60, 35) && checked_is(toggle, true, 3));

        VF_CHECK(native.stroke(XK_Tab) && focus_is(next));
        VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 60, 35) && focus_is(toggle) &&
                 toggle.disable() == OK && focus_is(toggle, false));
        VF_CHECK(native.pointer(XCB_BUTTON_RELEASE, 60, 35) &&
                 native.stroke(XK_Tab) && focus_is(next));
        VF_CHECK(checked_is(toggle, true, 3));
        VF_CHECK(toggle.enable() == OK && toggle.hide() == OK &&
                 native.stroke(XK_Tab) && focus_is(next));
        VF_CHECK(checked_is(toggle, true, 3));
        VF_CHECK(native.request_close() && window.wait_closed() == OK &&
                 !native.exists() && window.destruct() == OK);
        return true;
    }
}  // namespace

int main() { return exercise() ? 0 : 1; }
