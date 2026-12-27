// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/d2d1_control.hpp>

#include "../control_backend.hpp"

namespace view_ferry {
    D2D1Control::D2D1Control() noexcept {
        if (auto* backend = control_detail::Backend::get(*this)) {
            backend->native_paint = [](Control& control,
                                       ID2D1HwndRenderTarget& target,
                                       const RECT& client) noexcept {
                auto& owner = *control_detail::Backend::get(control);
                auto& state = owner.d2d_custom_state;
                if (!state) {
                    Microsoft::WRL::ComPtr<ID2D1Factory> factory;
                    target.GetFactory(factory.GetAddressOf());
                    if (!factory || FAILED(factory->CreateDrawingStateBlock(
                                        state.GetAddressOf()))) {
                        return ErrorCode::WINDOW_OPERATION_FAILED;
                    }
                }
                target.SaveDrawingState(state.Get());
                float dpi_x = 0;
                float dpi_y = 0;
                target.GetDpi(&dpi_x, &dpi_y);
                const auto result =
                    static_cast<D2D1Control&>(control).on_draw_d2d1({
                        {static_cast<int>(client.right),
                         static_cast<int>(client.bottom)},
                        owner.theme,
                        owner.d2d_generation,
                        target,
                    });
                target.RestoreDrawingState(state.Get());
                // The state block covers transform, antialiasing, text
                // parameters and tags. DPI is a separate target property.
                target.SetDpi(dpi_x, dpi_y);
                return result;
            };
        }
    }
}  // namespace view_ferry
