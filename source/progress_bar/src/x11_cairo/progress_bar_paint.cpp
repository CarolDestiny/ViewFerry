// SPDX-License-Identifier: Apache-2.0

#include "../progress_bar_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    ErrorCode ProgressBar::Impl::paint(Control& control,
                                       cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        auto& state = *static_cast<ProgressBar&>(control).impl_;
        const auto& theme = state.host.theme;
        const auto size = state.host.size;
        rounded_rect(target, 0, size, size.height / 2.0);
        set_color(target, theme.track);
        cairo_fill(target);

        constexpr int INSET = 3;
        if (size.width <= 2 * INSET || size.height <= 2 * INSET ||
            state.current <= state.minimum) {
            return cairo_result(cairo_status(target));
        }

        const auto width = size.width - 2 * INSET;
        const auto height = size.height - 2 * INSET;
        const auto numerator =
            static_cast<std::uint64_t>(width) * (state.current - state.minimum);
        const auto fill_width =
            static_cast<int>(numerator / (state.maximum - state.minimum));
        if (fill_width > 0) {
            cairo_save(target);
            cairo_translate(target, INSET, INSET);
            rounded_rect(target, 0, {fill_width, height}, height / 2.0);
            set_color(target, state.host.accepts_input() ? theme.accent
                                                         : theme.disabled_text);
            cairo_fill(target);
            cairo_restore(target);
        }
        return cairo_result(cairo_status(target));
    }
}  // namespace view_ferry
