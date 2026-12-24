// SPDX-License-Identifier: Apache-2.0

#include "../label_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    ErrorCode Label::Impl::paint(Control& control, cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        auto& state = *static_cast<Label&>(control).impl_;
        const auto& theme = state.host.theme;
        const int padding = theme.spacing;
        const auto text =
            state.style == LabelStyle::MUTED ? theme.muted : theme.text;
        return draw_text(
            target, state.value, theme, state.font_size(),
            {padding, 2, state.host.size.width - 2 * padding,
             state.host.size.height - 4},
            state.host.accepts_input() ? text : theme.disabled_text, false);
    }
}  // namespace view_ferry
