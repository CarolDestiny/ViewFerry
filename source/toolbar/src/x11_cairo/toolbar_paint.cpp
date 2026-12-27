// SPDX-License-Identifier: Apache-2.0

#include "../toolbar_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    ErrorCode Toolbar::Impl::paint(Control& control, cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        const auto& host = static_cast<Toolbar&>(control).impl_->host;
        set_color(target, host.theme.surface);
        cairo_paint(target);
        set_color(target, host.theme.border);
        cairo_rectangle(target, 0, host.size.height - 1, host.size.width, 1);
        cairo_fill(target);
        return cairo_result(cairo_status(target));
    }
}  // namespace view_ferry
