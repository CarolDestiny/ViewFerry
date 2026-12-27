// SPDX-License-Identifier: Apache-2.0

#include "../image_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    ErrorCode Image::Impl::paint(Control& control, cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        const auto& state = *static_cast<Image&>(control).impl_;
        set_color(target, state.host.theme.background);
        cairo_paint(target);
        if (state.pixel_data.empty()) {
            return cairo_result(cairo_status(target));
        }
        return paint_bgra(target, state.pixel_data.data(), state.image_size,
                          state.host.size);
    }
}  // namespace view_ferry
