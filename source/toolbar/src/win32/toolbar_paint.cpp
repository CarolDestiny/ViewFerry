// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include "../toolbar_impl.hpp"

namespace view_ferry {
    ErrorCode Toolbar::Impl::paint(Control& control,
                                   ID2D1HwndRenderTarget& target,
                                   const RECT& client) noexcept {
        auto& state = *static_cast<Toolbar&>(control).impl_;
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 0 || height <= 0) {
            return ErrorCode::SUCCESS;
        }
        const auto background_result = state.host.fill_background(
            client, D2D1::ColorF(state.host.theme.background));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        auto brush_result = state.host.solid_brush(
            D2D1::ColorF(state.host.theme.surface), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.FillRectangle(D2D1::RectF(0.0f, 0.0f,
                                         static_cast<float>(width),
                                         static_cast<float>(height)),
                             brush.Get());
        brush.Reset();
        brush_result = state.host.solid_brush(
            D2D1::ColorF(state.host.theme.border), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.DrawLine(D2D1::Point2F(0.0f, static_cast<float>(height) - 1.0f),
                        D2D1::Point2F(static_cast<float>(width),
                                      static_cast<float>(height) - 1.0f),
                        brush.Get(), 1.0f);
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
