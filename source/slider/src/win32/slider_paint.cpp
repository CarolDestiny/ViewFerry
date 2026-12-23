// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include "../slider_impl.hpp"

namespace view_ferry {
    ErrorCode Slider::Impl::paint(Control& control,
                                  ID2D1HwndRenderTarget& target,
                                  const RECT& client) noexcept {
        auto& state = *static_cast<Slider&>(control).impl_;
        const auto background_result =
            state.host.fill_background(client, D2D1::ColorF(D2D1::ColorF::White));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 0 || height <= 0) return ErrorCode::SUCCESS;
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        auto brush_result =
            state.host.solid_brush(D2D1::ColorF(0xCBD5E1), brush);
        if (brush_result != ErrorCode::SUCCESS)
            return brush_result;
        const bool horizontal = state.direction == SliderOrientation::HORIZONTAL;
        const float extent = static_cast<float>(horizontal ? width : height);
        const float center = static_cast<float>(horizontal ? height : width) / 2.0f;
        target.DrawLine(horizontal ? D2D1::Point2F(4.0f, center)
                                   : D2D1::Point2F(center, 4.0f),
                        horizontal ? D2D1::Point2F(extent - 4.0f, center)
                                   : D2D1::Point2F(center, extent - 4.0f),
                        brush.Get(), 4.0f);
        const double ratio = static_cast<double>(state.current - state.minimum) /
                             static_cast<double>(state.maximum - state.minimum);
        const float position = 4.0f + static_cast<float>(ratio) * (extent - 8.0f);
        brush.Reset();
        brush_result = state.host.solid_brush(
            D2D1::ColorF(0x2563EB), brush);
        if (brush_result != ErrorCode::SUCCESS)
            return brush_result;
        target.FillEllipse(D2D1::Ellipse(
            horizontal ? D2D1::Point2F(position, center)
                       : D2D1::Point2F(center, extent - position),
            7.0f, 7.0f), brush.Get());
        return ErrorCode::SUCCESS;
    }
}
