// SPDX-License-Identifier: Apache-2.0

#include <memory>
#include <view_ferry/cairo_control.hpp>

#include "../control_backend.hpp"
#include "control_paint.hpp"

namespace view_ferry {
    CairoControl::CairoControl() noexcept {
        if (auto* backend = control_detail::Backend::get(*this)) {
            backend->native_paint = [](Control& control,
                                       cairo_t* frame) noexcept {
                using control_detail::x11_detail::cairo_result;
                auto& owner = *control_detail::Backend::get(control);
                // The window compositor uses integer translations and a
                // rectangular clip. A child context on a bounded subsurface
                // cannot corrupt the shared frame's path or graphics state.
                double left, top, right, bottom;
                cairo_clip_extents(frame, &left, &top, &right, &bottom);
                if (left >= right || top >= bottom) {
                    return cairo_result(cairo_status(frame));
                }
                double x = left, y = top;
                cairo_user_to_device(frame, &x, &y);
                const std::unique_ptr<cairo_surface_t,
                                      decltype(&cairo_surface_destroy)>
                    surface(cairo_surface_create_for_rectangle(
                                cairo_get_group_target(frame), x, y,
                                right - left, bottom - top),
                            &cairo_surface_destroy);
                const auto status =
                    cairo_result(cairo_surface_status(surface.get()));
                if (status != ErrorCode::SUCCESS) {
                    return status;
                }
                const std::unique_ptr<cairo_t, decltype(&cairo_destroy)>
                    context(cairo_create(surface.get()), &cairo_destroy);
                cairo_translate(context.get(), -left, -top);
                const auto ready = cairo_result(cairo_status(context.get()));
                if (ready != ErrorCode::SUCCESS) {
                    return ready;
                }
                const auto result =
                    static_cast<CairoControl&>(control).on_draw_cairo(
                        {owner.size, owner.theme, context.get()});
                return result == ErrorCode::SUCCESS
                           ? cairo_result(cairo_status(context.get()))
                           : result;
            };
        }
    }
}  // namespace view_ferry
