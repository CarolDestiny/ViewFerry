// SPDX-License-Identifier: Apache-2.0

#include "../panel_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    ErrorCode Panel::Impl::paint(Control& control, cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        const auto& host = static_cast<Panel&>(control).impl_->host;
        set_color(target, host.theme.background);
        cairo_paint(target);
        return cairo_result(cairo_status(target));
    }
}  // namespace view_ferry
