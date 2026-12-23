// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include "../tab_view_impl.hpp"

namespace view_ferry {
    ErrorCode TabView::Impl::paint(Control& control,
                                   ID2D1HwndRenderTarget& target,
                                   const RECT& client) noexcept {
        auto& state = *static_cast<TabView&>(control).impl_;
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
            state.host.solid_brush(D2D1::ColorF(0xE5E7EB), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.FillRectangle(D2D1::RectF(0.0f, 0.0f,
                                         static_cast<float>(width), 30.0f),
                             brush.Get());
        if (state.pages.empty()) return ErrorCode::SUCCESS;
        const float tab_width = static_cast<float>(width) /
                                static_cast<float>(state.pages.size());
        for (std::size_t index = 0; index < state.pages.size(); ++index) {
            if (index == state.current) {
                brush.Reset();
                brush_result = state.host.solid_brush(
                    D2D1::ColorF(0x2563EB), brush);
                if (brush_result != ErrorCode::SUCCESS) {
                    return brush_result;
                }
                target.FillRectangle(D2D1::RectF(tab_width * index, 27.0f,
                                                 tab_width * (index + 1), 30.0f),
                                     brush.Get());
            }
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
