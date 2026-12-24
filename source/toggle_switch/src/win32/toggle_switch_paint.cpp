// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <algorithm>

#include "../toggle_switch_impl.hpp"

namespace view_ferry {
    ErrorCode ToggleSwitch::Impl::paint(Control& control,
                                        ID2D1HwndRenderTarget& target,
                                        const RECT& client) noexcept {
        auto& state = *static_cast<ToggleSwitch&>(control).impl_;
        const auto background_result = state.host.fill_background(
            client, D2D1::ColorF(state.host.theme.background));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 0 || height <= 8) {
            return ErrorCode::SUCCESS;
        }
        const float track_width = (std::min)(32.0f, static_cast<float>(width));
        const float track_height =
            (std::min)(18.0f,
                       (std::min)(static_cast<float>(height - 4), track_width));
        if (track_height <= 4.0f) {
            return ErrorCode::SUCCESS;
        }
        const float left = (static_cast<float>(width) - track_width) / 2.0f;
        const float top = (static_cast<float>(height) - track_height) / 2.0f;
        const auto track = D2D1::RoundedRect(
            D2D1::RectF(left, top, left + track_width, top + track_height),
            track_height / 2.0f, track_height / 2.0f);
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        const auto& style = state.host.theme;
        const bool enabled = state.host.accepts_input();
        const auto normal = state.checked ? style.accent : style.track;
        const auto hover = state.checked ? style.focus : style.border;
        const auto color =
            D2D1::ColorF(enabled ? (state.press != Press::NONE
                                        ? style.focus
                                        : state.host.hover_color(normal, hover))
                                 : style.disabled);
        auto brush_result = state.host.solid_brush(color, brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.FillRoundedRectangle(track, brush.Get());
        if (enabled && GetFocus() == state.host.window) {
            brush_result =
                state.host.solid_brush(D2D1::ColorF(style.focus), brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            target.DrawRoundedRectangle(track, brush.Get(), 1.5f);
        }
        brush.Reset();
        brush_result = state.host.solid_brush(
            D2D1::ColorF(enabled && state.checked ? style.on_accent
                                                  : style.text),
            brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        const float radius = track_height / 2.0f - 2.0f;
        const float center_x = state.checked
                                   ? left + track_width - radius - 2.0f
                                   : left + radius + 2.0f;
        target.FillEllipse(
            D2D1::Ellipse(D2D1::Point2F(center_x, top + track_height / 2.0f),
                          radius, radius),
            brush.Get());
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
