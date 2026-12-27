// SPDX-License-Identifier: Apache-2.0

#include "../status_bar_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    ErrorCode StatusBar::Impl::paint(Control& control,
                                     cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        const auto& state = *static_cast<StatusBar&>(control).impl_;
        const auto size = state.host.size;
        const auto& theme = state.host.theme;
        if (size.width <= 4 || size.height <= 4) {
            return ErrorCode::SUCCESS;
        }
        const int pad = theme.spacing;
        const auto status =
            draw_text(target, state.value, theme, theme.font_size,
                      {pad, 2, size.width - 2 * pad, size.height - 8},
                      theme.muted, false);
        if (status != ErrorCode::SUCCESS || !state.progress_visible) {
            return status;
        }
        set_color(target, theme.accent);
        cairo_rectangle(target, 0, size.height - 4,
                        size.width * (state.progress_value / 100.0), 2);
        cairo_fill(target);
        return cairo_result(cairo_status(target));
    }
}  // namespace view_ferry
