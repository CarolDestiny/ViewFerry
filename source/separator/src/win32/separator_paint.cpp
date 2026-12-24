// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include "../separator_impl.hpp"

namespace view_ferry {
    ErrorCode Separator::Impl::paint(Control& control,
                                     ID2D1HwndRenderTarget& target,
                                     const RECT& client) noexcept {
        auto& state = *static_cast<Separator&>(control).impl_;
        const auto background_result = state.host.fill_background(
            client, D2D1::ColorF(state.host.theme.background));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 0 || height <= 0) {
            return ErrorCode::SUCCESS;
        }
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        const auto brush_result = state.host.solid_brush(
            D2D1::ColorF(state.host.theme.border), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        if (state.value == SeparatorOrientation::HORIZONTAL) {
            const float y = static_cast<float>(height) / 2.0f;
            target.DrawLine(D2D1::Point2F(0.0f, y),
                            D2D1::Point2F(static_cast<float>(width), y),
                            brush.Get(), 1.0f);
        } else {
            const float x = static_cast<float>(width) / 2.0f;
            target.DrawLine(D2D1::Point2F(x, 0.0f),
                            D2D1::Point2F(x, static_cast<float>(height)),
                            brush.Get(), 1.0f);
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
