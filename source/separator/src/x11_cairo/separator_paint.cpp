// SPDX-License-Identifier: Apache-2.0

#include "../separator_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    ErrorCode Separator::Impl::paint(Control& control,
                                     cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        const auto& state = *static_cast<Separator&>(control).impl_;
        const auto size = state.host.size;
        set_color(target, state.host.theme.border);
        if (state.value == SeparatorOrientation::HORIZONTAL) {
            cairo_rectangle(target, 0, size.height / 2, size.width, 1);
        } else {
            cairo_rectangle(target, size.width / 2, 0, 1, size.height);
        }
        cairo_fill(target);
        return cairo_result(cairo_status(target));
    }
}  // namespace view_ferry
