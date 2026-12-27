// SPDX-License-Identifier: Apache-2.0

#include <algorithm>

#include "../radio_button_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    ErrorCode RadioButton::Impl::paint(Control& control,
                                       cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        auto& state = *static_cast<RadioButton&>(control).impl_;
        const auto size = state.host.size;
        if (size.width <= 4 || size.height <= 4) {
            return ErrorCode::SUCCESS;
        }

        const auto& theme = state.host.theme;
        const bool enabled = state.host.accepts_input();
        const auto tone =
            enabled ? (state.active() || state.press != Press::NONE
                           ? theme.focus
                           : state.host.hover_color(theme.muted, theme.focus))
                    : theme.track;
        const double radius =
            std::min(16, std::min(size.width, size.height) - 4) / 2.0;
        const double x = 2.0 + radius;
        const double y = size.height / 2.0;
        constexpr double FULL_CIRCLE = 6.283185307179586;
        cairo_arc(target, x, y, radius, 0.0, FULL_CIRCLE);
        set_color(target, tone);
        cairo_set_line_width(target, 2.0);
        cairo_stroke(target);
        if (state.checked) {
            cairo_arc(target, x, y, radius / 2.0, 0.0, FULL_CIRCLE);
            set_color(target, enabled ? theme.accent : theme.disabled_text);
            cairo_fill(target);
        }

        const int inset = 18 + theme.spacing;
        return draw_text(target, state.label, theme, theme.font_size,
                         {inset, 2, size.width - inset - 2, size.height - 4},
                         enabled ? theme.text : theme.disabled_text, false);
    }
}  // namespace view_ferry
