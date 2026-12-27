// SPDX-License-Identifier: Apache-2.0

#include <algorithm>

#include "../slider_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    ErrorCode Slider::Impl::paint(Control& control, cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        auto& state = *static_cast<Slider&>(control).impl_;
        const auto size = state.host.size;
        if (size.width <= 0 || size.height <= 0) {
            return ErrorCode::SUCCESS;
        }

        const bool horizontal =
            state.direction == SliderOrientation::HORIZONTAL;
        const int extent = horizontal ? size.width : size.height;
        const int inset = track_inset(extent);
        const int end = extent - inset;
        const double center = (horizontal ? size.height : size.width) / 2.0;
        const auto& theme = state.host.theme;
        set_color(target, theme.track);
        cairo_move_to(target, horizontal ? inset : center,
                      horizontal ? center : inset);
        cairo_line_to(target, horizontal ? end : center,
                      horizontal ? center : end);
        cairo_set_line_width(target, 4.0);
        cairo_stroke(target);

        const double fraction =
            (static_cast<double>(state.current) - state.minimum) /
            (static_cast<double>(state.maximum) - state.minimum);
        const double position = inset + fraction * (end - inset);
        const double radius = std::min(static_cast<double>(inset), center);
        if (radius <= 0.0) {
            return cairo_result(cairo_status(target));
        }
        constexpr double FULL_CIRCLE = 6.283185307179586;
        cairo_arc(target, horizontal ? position : center,
                  horizontal ? center : extent - position, radius, 0.0,
                  FULL_CIRCLE);
        const bool enabled = state.host.accepts_input();
        const auto color =
            enabled ? (state.drag == Drag::ACTIVE
                           ? theme.focus
                           : state.host.hover_color(theme.accent, theme.focus))
                    : theme.disabled_text;
        set_color(target, color);
        if (enabled && state.host.owner->focused(state.host)) {
            cairo_fill_preserve(target);
            set_color(target, theme.focus);
            cairo_set_line_width(target, 1.5);
            cairo_stroke(target);
        } else {
            cairo_fill(target);
        }
        return cairo_result(cairo_status(target));
    }
}  // namespace view_ferry
