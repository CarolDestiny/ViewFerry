// SPDX-License-Identifier: Apache-2.0

#include <algorithm>

#include "../toggle_switch_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    ErrorCode ToggleSwitch::Impl::paint(Control& control,
                                        cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        auto& state = *static_cast<ToggleSwitch&>(control).impl_;
        const auto size = state.host.size;
        if (size.width <= 0 || size.height <= 8) {
            return ErrorCode::SUCCESS;
        }
        const int width = std::min(32, size.width);
        const int height = std::min(18, std::min(size.height - 4, width));
        if (height <= 4) {
            return ErrorCode::SUCCESS;
        }

        const auto& theme = state.host.theme;
        const bool enabled = state.host.accepts_input();
        const auto normal = state.checked ? theme.accent : theme.track;
        const auto hover = state.checked ? theme.focus : theme.border;
        const auto color = enabled
                               ? (state.press != Press::NONE
                                      ? theme.focus
                                      : state.host.hover_color(normal, hover))
                               : theme.disabled;

        cairo_save(target);
        cairo_translate(target, (size.width - width) / 2.0,
                        (size.height - height) / 2.0);
        rounded_rect(target, 0.0, {width, height}, height / 2.0);
        set_color(target, color);
        if (state.active()) {
            cairo_fill_preserve(target);
            set_color(target, theme.focus);
            cairo_set_line_width(target, 1.5);
            cairo_stroke(target);
        } else {
            cairo_fill(target);
        }

        const double radius = height / 2.0 - 2.0;
        const double center =
            state.checked ? width - radius - 2.0 : radius + 2.0;
        constexpr double FULL_CIRCLE = 6.283185307179586;
        cairo_arc(target, center, height / 2.0, radius, 0.0, FULL_CIRCLE);
        set_color(target,
                  enabled && state.checked ? theme.on_accent : theme.text);
        cairo_fill(target);
        cairo_restore(target);
        return cairo_result(cairo_status(target));
    }
}  // namespace view_ferry
