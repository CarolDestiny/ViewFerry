// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_X11_CAIRO_CONTROL_PAINT_HPP_
#define VIEW_FERRY_X11_CAIRO_CONTROL_PAINT_HPP_

#include <cairo.h>

#include <view_ferry/control.hpp>

namespace view_ferry {
    namespace control_detail {
        namespace x11_detail {
            void set_color(cairo_t* target, std::uint32_t rgb) noexcept;
            void rounded_rect(cairo_t* target, double inset, ControlSize size,
                              double radius) noexcept;
            ErrorCode cairo_result(cairo_status_t status) noexcept;
            ErrorCode paint_bgra(cairo_t* target, const std::uint8_t* pixels,
                                 Size source, ControlSize destination) noexcept;
            ErrorCode draw_text(cairo_t* target, const std::string& text,
                                const Theme& theme, float font_size,
                                Rect bounds, std::uint32_t color,
                                bool centered) noexcept;
            ErrorCode measure_text(const std::string& text, const Theme& theme,
                                   float font_size, int inner, int dx, int dy,
                                   int limit, ControlSize& result) noexcept;
        }  // namespace x11_detail
    }  // namespace control_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_X11_CAIRO_CONTROL_PAINT_HPP_
