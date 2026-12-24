// SPDX-License-Identifier: Apache-2.0

#include <algorithm>

#include "../check_box_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    ErrorCode CheckBox::Impl::paint(Control& control,
                                    cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        auto& state = *static_cast<CheckBox&>(control).impl_;
        const auto& theme = state.host.theme;
        const auto size = state.host.size;
        if (size.width <= 4 || size.height <= 4) {
            return ErrorCode::SUCCESS;
        }

        const int side = std::min(16, std::min(size.width, size.height) - 4);
        const double top = (size.height - side) / 2.0;
        const bool enabled = state.host.accepts_input();
        const bool pressed = state.press == Press::MOUSE
                                 ? state.hovered
                                 : state.press != Press::NONE;
        auto fill = enabled ? state.host.hover_color(theme.muted, theme.focus)
                            : theme.track;
        if (state.checked) {
            fill = enabled ? theme.accent : theme.disabled_text;
        } else if (enabled && pressed) {
            fill = theme.focus;
        }

        cairo_save(target);
        cairo_translate(target, 2, top);
        rounded_rect(target, 0, {side, side}, theme.radius);
        set_color(target, fill);
        if (state.active()) {
            cairo_fill_preserve(target);
            set_color(target, theme.focus);
            cairo_set_line_width(target, 1.5);
            cairo_stroke(target);
        } else {
            cairo_fill(target);
        }

        if (state.checked) {
            set_color(target, theme.on_accent);
            cairo_set_line_width(target, std::min(2.0, side / 6.0));
            cairo_set_line_cap(target, CAIRO_LINE_CAP_ROUND);
            cairo_set_line_join(target, CAIRO_LINE_JOIN_ROUND);
            cairo_move_to(target, side * 0.19, side * 0.52);
            cairo_line_to(target, side * 0.42, side * 0.78);
            cairo_line_to(target, side * 0.86, side * 0.25);
            cairo_stroke(target);
        }
        cairo_restore(target);

        const int inset = 18 + theme.spacing;
        return draw_text(target, state.label, theme, theme.font_size,
                         {inset, 2, size.width - inset - 2, size.height - 4},
                         enabled ? theme.text : theme.disabled_text, false);
    }
}  // namespace view_ferry
