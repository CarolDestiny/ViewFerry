// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/panel.hpp>
#include <view_ferry/tab_view.hpp>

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

    struct Pages final : TabView {
        std::atomic<unsigned> edits{0};
        void on_selection_edited(std::size_t) noexcept override { ++edits; }
    };

    bool focused(Control& control) noexcept {
        bool result = false;
        return control.is_focused(result) == OK && result;
    }

    bool selected(TabView& tabs, std::size_t expected) noexcept {
        std::size_t result = TabView::NO_SELECTION;
        return tabs.current_index(result) == OK && result == expected;
    }
}  // namespace

int main() {
    using namespace view_ferry;
    using namespace view_ferry_test;
    Button first_button, second_button;
    Panel first, second;
    Pages tabs;
    MainWindows window;
    NativeWindow native;
    LayoutConstraints button;
    button.left = layout_pixels(10);
    button.top = layout_pixels(12);
    button.width = layout_pixels(96);
    button.height = layout_pixels(27);
    VF_CHECK(first.add_child(first_button, button) == OK &&
             second.add_child(second_button, button) == OK &&
             tabs.add_page(first, "First") == OK &&
             tabs.add_page(second, "Second") == OK &&
             tabs.set_position({20, 20}) == OK &&
             tabs.set_size({260, 160}) == OK && window.construct() == OK &&
             window.set_title("X11 tab probe") == OK &&
             window.attach(tabs) == OK && window.show() == OK);
    Theme theme;
    VF_CHECK(
        window.theme(theme) == OK && native.ready() &&
        wait_until([&] { return native.find("X11 tab probe"); }) &&
        wait_until([&] { return native.has_color(34, 48, theme.accent); }));

    VF_CHECK(tabs.focus() == OK && native.stroke(XK_Tab) &&
             wait_until([&] { return focused(first_button); }));
    VF_CHECK(tabs.set_current_index(1) == OK && focused(tabs) &&
             tabs.edits == 0);
    VF_CHECK(native.stroke(XK_Tab) &&
             wait_until([&] { return focused(second_button); }));
    VF_CHECK(tabs.focus() == OK && native.stroke(XK_Home) &&
             wait_until([&] { return selected(tabs, 0) && tabs.edits == 1; }));
    VF_CHECK(native.click(215, 30) &&
             wait_until([&] { return selected(tabs, 1) && tabs.edits == 2; }));
    VF_CHECK(
        wait_until([&] { return native.has_color(215, 48, theme.accent); }));
    VF_CHECK(window.destruct() == OK);
    return 0;
}
