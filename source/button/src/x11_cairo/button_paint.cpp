// SPDX-License-Identifier: Apache-2.0

#include <algorithm>

#include "../button_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    ErrorCode Button::Impl::paint(Control& control, cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        auto& state = *static_cast<Button&>(control).impl_;
        const auto& style = state.host.theme;
        const ControlSize size = state.host.size;
        if (size.width <= 2 || size.height <= 2) {
            return ErrorCode::SUCCESS;
        }

        const bool enabled = state.host.accepts_input();
        const bool down = state.press == Press::MOUSE
                              ? state.hovered
                              : state.press != Press::NONE;
        const auto background =
            enabled
                ? (down ? style.pressed
                        : state.host.hover_color(style.surface, style.hover))
                : style.disabled;
        const auto border =
            enabled ? state.host.hover_color(style.border, style.focus)
                    : style.border;
        rounded_rect(target, 1, size, style.radius);
        set_color(target, background);
        cairo_fill_preserve(target);
        set_color(target, border);
        cairo_set_line_width(target, 1.0);
        cairo_stroke(target);

        if (state.active() && size.width > 12 && size.height > 12) {
            rounded_rect(target, 4, size, std::max(0.0f, style.radius - 2.0f));
            set_color(target, style.focus);
            cairo_set_line_width(target, 1.5);
            cairo_stroke(target);
        }

        const int padding = style.spacing;
        return draw_text(target, state.label, style, style.font_size,
                         {padding, padding, size.width - 2 * padding,
                          size.height - 2 * padding},
                         enabled ? style.text : style.disabled_text, true);
    }
}  // namespace view_ferry
