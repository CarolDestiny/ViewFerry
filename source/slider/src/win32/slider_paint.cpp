// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <algorithm>

#include "../slider_impl.hpp"

namespace view_ferry {
    ErrorCode Slider::Impl::paint(Control& control,
                                  ID2D1HwndRenderTarget& target,
                                  const RECT& client) noexcept {
        auto& state = *static_cast<Slider&>(control).impl_;
        const auto background_result = state.host.fill_background(
            client, D2D1::ColorF(state.host.theme.background));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 0 || height <= 0) return ErrorCode::SUCCESS;
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        auto brush_result =
            state.host.solid_brush(D2D1::ColorF(state.host.theme.track), brush);
        if (brush_result != ErrorCode::SUCCESS) return brush_result;
        const bool horizontal =
            state.direction == SliderOrientation::HORIZONTAL;
        const int extent = horizontal ? width : height;
        const auto inset = static_cast<float>(track_inset(extent));
        const float end = static_cast<float>(extent) - inset;
        const float center =
            static_cast<float>(horizontal ? height : width) / 2.0f;
        target.DrawLine(horizontal ? D2D1::Point2F(inset, center)
                                   : D2D1::Point2F(center, inset),
                        horizontal ? D2D1::Point2F(end, center)
                                   : D2D1::Point2F(center, end),
                        brush.Get(), 4.0f);
        const double ratio =
            (static_cast<double>(state.current) - state.minimum) /
            (static_cast<double>(state.maximum) - state.minimum);
        const float position =
            inset + static_cast<float>(ratio) * (end - inset);
        brush.Reset();
        const auto& style = state.host.theme;
        const auto color =
            state.host.accepts_input()
                ? (state.drag == Drag::ACTIVE
                       ? style.focus
                       : state.host.hover_color(style.accent, style.focus))
                : style.disabled_text;
        brush_result = state.host.solid_brush(D2D1::ColorF(color), brush);
        if (brush_result != ErrorCode::SUCCESS) return brush_result;
        const float radius =
            (std::min)(inset,
                       (std::min)(static_cast<float>(THUMB_RADIUS), center));
        const auto thumb = D2D1::Ellipse(
            horizontal
                ? D2D1::Point2F(position, center)
                : D2D1::Point2F(center, static_cast<float>(extent) - position),
            radius, radius);
        target.FillEllipse(thumb, brush.Get());
        if (state.host.accepts_input() && GetFocus() == state.host.window) {
            brush_result =
                state.host.solid_brush(D2D1::ColorF(style.focus), brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            target.DrawEllipse(thumb, brush.Get(), 1.5f);
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
