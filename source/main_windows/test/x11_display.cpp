// SPDX-License-Identifier: Apache-2.0

#include <unistd.h>

#include <cstdio>
#include <string>
#include <view_ferry/image.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/separator.hpp>
#include <view_ferry/status_bar.hpp>

#include "x11_test_window.hpp"

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;
    using view_ferry_test::wait_until;
    constexpr auto OK = ErrorCode::SUCCESS;
    view_ferry_test::NativeWindow native;
    Image image;
    Separator rule;
    StatusBar status;
    MainWindows window;
    auto theme = light_theme();
    theme.background = 0;
    theme.border = 0x73b3df;
    theme.accent = 0x00ff00;
    const auto title = "ViewFerry X11 display " + std::to_string(getpid());

    VF_CHECK(native.ready() && window.construct() == OK);
    VF_CHECK(window.set_title(title) == OK && window.set_size(288, 120) == OK);
    VF_CHECK(window.set_theme(theme) == OK);
    VF_CHECK(image.set_position({10, 8}) == OK &&
             image.set_size({60, 40}) == OK);
    VF_CHECK(image.set_pixels({2, 1}, {0, 0, 255, 255, 128, 0, 0, 128}) == OK);
    VF_CHECK(rule.set_position({80, 8}) == OK &&
             rule.set_size({150, 40}) == OK);
    VF_CHECK(status.set_position({10, 60}) == OK &&
             status.set_size({200, 40}) == OK && status.set_progress(40) == OK);
    VF_CHECK(window.attach(image) == OK && window.attach(rule) == OK &&
             window.attach(status) == OK && window.show() == OK);
    VF_CHECK(wait_until(
        [&] { return native.find(title) && native.is_mapped(true); }));
    VF_CHECK(wait_until([&] {
        return native.has_color(10, 8, 0xff0000) &&
               native.has_color(69, 47, 0x000080) &&
               native.has_color(70, 47, theme.background) &&
               native.has_color(88, 28, theme.border) &&
               native.has_color(88, 27, theme.background) &&
               native.has_color(89, 97, theme.accent) &&
               native.has_color(90, 97, theme.background);
    }));

    const auto blank = native.pixels(10, 61, 200, 31);
    VF_CHECK(!blank.empty());
    VF_CHECK(status.set_text("Ready") == OK && status.set_progress(200) == OK);
    VF_CHECK(rule.set_orientation(SeparatorOrientation::VERTICAL) == OK);
    VF_CHECK(image.set_pixels({1, 1}, {0, 255, 0, 255}) == OK);
    VF_CHECK(wait_until([&] {
        return native.has_color(69, 47, 0x00ff00) &&
               native.has_color(155, 10, theme.border) &&
               native.has_color(88, 28, theme.background) &&
               native.has_color(209, 97, theme.accent) &&
               native.pixels(10, 61, 200, 31) != blank;
    }));

    VF_CHECK(image.clear() == OK && status.set_progress_visible(false) == OK &&
             status.set_text("") == OK);
    VF_CHECK(wait_until([&] {
        return native.has_color(69, 47, theme.background) &&
               native.has_color(89, 97, theme.background) &&
               native.pixels(10, 61, 200, 31) == blank;
    }));
    theme.background = 0xeaf1fa;
    theme.border = 0x475569;
    VF_CHECK(window.set_theme(theme) == OK);
    VF_CHECK(wait_until([&] {
        return native.has_color(155, 10, theme.border) &&
               native.has_color(154, 10, theme.background) &&
               native.has_color(10, 8, theme.background);
    }));
    VF_CHECK(window.destruct() == OK);
    return 0;
}
