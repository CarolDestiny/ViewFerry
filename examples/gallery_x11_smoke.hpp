// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_GALLERY_X11_SMOKE_HPP_
#define VIEW_FERRY_EXAMPLES_GALLERY_X11_SMOKE_HPP_

#include <cstdio>
#include <string>
#include <view_ferry/button.hpp>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/scroll_view.hpp>

#include "gallery_task.hpp"
#include "x11_test_window.hpp"

namespace demo {
    namespace gallery_test {
        using namespace view_ferry;
        using view_ferry_test::wait_until;
        constexpr auto OK = ErrorCode::SUCCESS;

        struct Bounds {
            ControlPosition origin{};
            ControlSize size{};

            bool locate(Control& control) {
                if (control.size(size) != OK || size.width <= 0 ||
                    size.height <= 0) {
                    return false;
                }
                origin = {0, 0};
                for (auto* item = &control; item;) {
                    ControlPosition offset{};
                    if (item->position(offset) != OK ||
                        item->parent(item) != OK) {
                        return false;
                    }
                    origin.x += offset.x;
                    origin.y += offset.y;
                }
                return true;
            }
        };

#define VF_GALLERY_CHECK(expression)                                      \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return false;                                                 \
        }                                                                 \
    } while (false)

        inline bool run(MainWindows& window, ComboBox& mirrors,
                        TransferSpeed& slider, Button& start,
                        ProgressBar& progress, ProgressDriver& driver,
                        ItemModel& rows, ScrollView& viewport, Control& chart) {
            view_ferry_test::NativeWindow native;
            VF_GALLERY_CHECK(native.ready() && window.show() == OK);
            VF_GALLERY_CHECK(wait_until([&] {
                return native.find("ViewFerry Control Gallery") &&
                       native.is_mapped(true);
            }));
            Bounds combo, track, button;
            VF_GALLERY_CHECK(combo.locate(mirrors) && track.locate(slider) &&
                             button.locate(start));
            VF_GALLERY_CHECK(
                native.click(combo.origin.x + combo.size.width - 10,
                             combo.origin.y + combo.size.height / 2));
            VF_GALLERY_CHECK(native.stroke(XK_Down) &&
                             native.stroke(XK_Return));
            VF_GALLERY_CHECK(wait_until([&] {
                std::size_t selected = 0;
                return mirrors.current_index(selected) == OK && selected == 2;
            }));

            const auto x = track.origin.x;
            const auto y = track.origin.y + track.size.height / 2;
            const auto end = x + track.size.width;
            const auto at_limit = [&](int expected) {
                int value = 0;
                return slider.value(value) == OK && value == expected;
            };
            VF_GALLERY_CHECK(native.pointer(XCB_BUTTON_PRESS, x + 10, y) &&
                             native.pointer(XCB_MOTION_NOTIFY, end + 7, y));
            VF_GALLERY_CHECK(wait_until([&] { return at_limit(100); }));
            VF_GALLERY_CHECK(native.pointer(XCB_MOTION_NOTIFY, x - 12, y));
            VF_GALLERY_CHECK(wait_until([&] { return at_limit(10); }));
            VF_GALLERY_CHECK(native.pointer(XCB_BUTTON_RELEASE, end, y));
            VF_GALLERY_CHECK(wait_until([&] { return at_limit(100); }));

            const auto before = rows.revision();
            for (int i = 0; i < 6; ++i) {
                VF_GALLERY_CHECK(
                    native.click(button.origin.x + button.size.width / 2,
                                 button.origin.y + button.size.height / 2));
            }
            unsigned value = 0;
            VF_GALLERY_CHECK(wait_until([&] {
                return driver.running() && progress.value(value) == OK &&
                       value > 0 && rows.revision() == before + 1;
            }));
            const auto at_resize = value;
            VF_GALLERY_CHECK(native.resize(480, 460) &&
                             native.resize(844, 672));
            VF_GALLERY_CHECK(wait_until([&] {
                return progress.value(value) == OK && value > at_resize;
            }));
            VF_GALLERY_CHECK(wait_until([&] {
                return !driver.running() && rows.revision() == before + 2 &&
                       progress.value(value) == OK && value == 100;
            }));

            ControlSize extent{};
            VF_GALLERY_CHECK(viewport.content_size(extent) == OK &&
                             viewport.set_scroll_offset({0, extent.height}) ==
                                 OK);
            Bounds graph;
            VF_GALLERY_CHECK(graph.locate(chart));
            const auto sample = [&] {
                return native.pixels(graph.origin.x, graph.origin.y,
                                     graph.size.width, graph.size.height);
            };
            const auto accent = light_theme().accent;
            VF_GALLERY_CHECK(wait_until([&] {
                const auto point_x = graph.origin.x + graph.size.width - 14 -
                                     (graph.size.width - 28) / 48;
                const auto point_y = graph.origin.y + graph.size.height - 14 -
                                     (graph.size.height - 28) * 83 / 100;
                return native.has_color(point_x, point_y, accent);
            }));
            const auto line = sample();
            VF_GALLERY_CHECK(!line.empty());
            VF_GALLERY_CHECK(native.click(graph.origin.x + 60,
                                          graph.origin.y + 60,
                                          XCB_BUTTON_INDEX_3) &&
                             native.stroke(XK_Home) && native.stroke(XK_Down) &&
                             native.stroke(XK_Return));
            // The last bar extends to the baseline unlike the line chart.
            VF_GALLERY_CHECK(wait_until([&] {
                const auto point_x = graph.origin.x + graph.size.width - 14 -
                                     (graph.size.width - 28) / 48;
                const auto point_y = graph.origin.y + graph.size.height - 24;
                return native.has_color(point_x, point_y, accent) &&
                       sample() != line;
            }));
            VF_GALLERY_CHECK(native.request_close());
            return window.wait_closed() == OK;
        }
#undef VF_GALLERY_CHECK
    }  // namespace gallery_test
}  // namespace demo

#endif  // VIEW_FERRY_EXAMPLES_GALLERY_X11_SMOKE_HPP_
