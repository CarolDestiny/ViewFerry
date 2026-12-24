// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include "../progress_bar_impl.hpp"

namespace view_ferry {
    ErrorCode ProgressBar::Impl::paint(Control& control,
                                       ID2D1HwndRenderTarget& target,
                                       const RECT& client) noexcept {
        auto& state = *static_cast<ProgressBar&>(control).impl_;
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 0 || height <= 0) {
            return ErrorCode::SUCCESS;
        }

        // Rounded geometry does not cover the corner pixels. Clear the full
        // render target first so an invalidated frame cannot retain the
        // native window's background in those pixels.
        const auto background_result = state.host.fill_background(
            client, D2D1::ColorF(state.host.theme.background));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        const auto background = D2D1::ColorF(state.host.theme.track);
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        auto brush_result = state.host.solid_brush(background, brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        const float radius = static_cast<float>(height) / 2.0f;
        const auto track = D2D1::RoundedRect(
            D2D1::RectF(0.0f, 0.0f, static_cast<float>(width),
                        static_cast<float>(height)),
            radius, radius);
        target.FillRoundedRectangle(track, brush.Get());

        if (state.current <= state.minimum || state.maximum <= state.minimum ||
            height <= 6 || width <= 6) {
            return ErrorCode::SUCCESS;
        }

        const int inset = 3;
        const int inner_width = width - inset * 2;
        const int inner_height = height - inset * 2;
        const auto numerator =
            static_cast<unsigned long long>(inner_width) *
            static_cast<unsigned long long>(
                static_cast<long long>(state.current) - state.minimum);
        const auto denominator = static_cast<unsigned long long>(
            static_cast<long long>(state.maximum) - state.minimum);
        const auto fill_width = static_cast<int>(numerator / denominator);
        if (fill_width <= 0) {
            return ErrorCode::SUCCESS;
        }
        brush.Reset();
        brush_result = state.host.solid_brush(
            D2D1::ColorF(state.host.enabled ? state.host.theme.accent
                                            : state.host.theme.disabled_text),
            brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        const auto fill = D2D1::RoundedRect(
            D2D1::RectF(static_cast<float>(inset), static_cast<float>(inset),
                        static_cast<float>(inset + fill_width),
                        static_cast<float>(inset + inner_height)),
            static_cast<float>(inner_height) / 2.0f,
            static_cast<float>(inner_height) / 2.0f);
        target.FillRoundedRectangle(fill, brush.Get());
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
