// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/radio_button.hpp>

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

    struct Radio final : RadioButton {
        std::atomic<unsigned> edits{0};
        void on_selected() noexcept override { ++edits; }
    };

    struct Container final : Control {
        bool on_tab_stop() const noexcept override { return false; }
    };

    bool checked_is(const Radio& radio, bool expected, unsigned edits) {
        return wait_until([&] {
            bool checked = false;
            return radio.is_checked(checked) == OK && checked == expected &&
                   radio.edits.load() == edits;
        });
    }

    bool focus_is(const Radio& radio, bool expected = true) {
        return wait_until([&] {
            bool focused = false;
            return radio.is_focused(focused) == OK && focused == expected;
        });
    }

    bool exercise() {
        Radio first, second, third, nested;
        Container parent;
        MainWindows window;
        const char title[] = "ViewFerry X11 radio buttons";
        VF_CHECK(window.construct() == OK && window.set_title(title) == OK &&
                 window.set_size(190, 190) == OK);
        VF_CHECK(
            first.set_text("First") == OK && second.set_text("Second") == OK &&
            third.set_text("Third") == OK && nested.set_text("Nested") == OK);
        VF_CHECK(
            first.set_group("fruit") == OK && second.set_group("fruit") == OK &&
            third.set_group("fruit") == OK && nested.set_group("fruit") == OK);
        VF_CHECK(first.set_position({20, 16}) == OK &&
                 second.set_position({20, 49}) == OK &&
                 third.set_position({20, 82}) == OK &&
                 parent.set_position({20, 119}) == OK);
        VF_CHECK(first.set_size({140, 26}) == OK &&
                 second.set_size({140, 26}) == OK &&
                 third.set_size({140, 26}) == OK &&
                 parent.set_size({140, 52}) == OK &&
                 nested.set_size({140, 26}) == OK);

        VF_CHECK(first.set_checked(true) == OK &&
                 second.set_checked(true) == OK &&
                 nested.set_checked(true) == OK);
        VF_CHECK(window.attach(first) == OK && window.attach(second) == OK &&
                 window.attach(third) == OK && window.attach(parent) == OK &&
                 window.attach(nested, parent) == OK && window.show() == OK);
        VF_CHECK(checked_is(first, false, 0) && checked_is(second, true, 0) &&
                 checked_is(nested, true, 0));

        NativeWindow native;
        VF_CHECK(native.ready() &&
                 wait_until([&] { return native.find(title); }));
        VF_CHECK(wait_until([&] { return native.is_mapped(true); }));
        const auto theme = light_theme();
        VF_CHECK(
            wait_until([&] { return native.has_color(30, 62, theme.accent); }));
        VF_CHECK(native.stroke(XK_Tab) && focus_is(first));
        VF_CHECK(native.stroke(XK_space) && checked_is(first, true, 1) &&
                 checked_is(second, false, 0) && checked_is(nested, true, 0));
        VF_CHECK(
            wait_until([&] { return native.has_color(30, 29, theme.accent); }));

        VF_CHECK(second.disable() == OK);
        VF_CHECK(native.stroke(XK_Right) && focus_is(third) &&
                 checked_is(third, true, 1) && checked_is(first, false, 1));
        VF_CHECK(third.hide() == OK && focus_is(third, false));
        VF_CHECK(native.stroke(XK_Tab) && focus_is(first));
        VF_CHECK(native.stroke(XK_Return) && checked_is(first, true, 2) &&
                 checked_is(third, false, 1));
        VF_CHECK(third.show() == OK && second.enable() == OK);

        VF_CHECK(native.click(30, 62) && focus_is(second) &&
                 checked_is(second, true, 1) && checked_is(first, false, 2));
        VF_CHECK(native.key(XCB_KEY_PRESS, XK_space) && second.hide() == OK &&
                 focus_is(second, false));
        VF_CHECK(native.key(XCB_KEY_RELEASE, XK_space) &&
                 native.stroke(XK_Tab) && focus_is(first) &&
                 checked_is(second, true, 1));
        VF_CHECK(native.stroke(XK_Left) && focus_is(third) &&
                 checked_is(third, true, 2) && checked_is(second, false, 1));
        VF_CHECK(checked_is(nested, true, 0));

        // A measured sibling can leave and rejoin without keeping stale input.
        VF_CHECK(window.detach(first) == OK && window.attach(first) == OK);
        VF_CHECK(first.set_checked(true) == OK && checked_is(first, true, 2) &&
                 checked_is(third, false, 2));
        VF_CHECK(native.request_close() && window.wait_closed() == OK &&
                 !native.exists() && window.destruct() == OK);
        return true;
    }
}  // namespace

int main() { return exercise() ? 0 : 1; }
