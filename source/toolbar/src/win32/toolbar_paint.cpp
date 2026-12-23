// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include "../toolbar_impl.hpp"

namespace view_ferry {
    ErrorCode Toolbar::Impl::paint(Control& control,
                                   ID2D1HwndRenderTarget& target,
                                   const RECT& client) noexcept {
        (void)control;
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 0 || height <= 0) {
            return ErrorCode::SUCCESS;
        }
        target.Clear(D2D1::ColorF(D2D1::ColorF::White));
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        if (FAILED(target.CreateSolidColorBrush(D2D1::ColorF(0xF3F4F6),
                                                brush.GetAddressOf()))) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        target.FillRectangle(D2D1::RectF(0.0f, 0.0f,
                                         static_cast<float>(width),
                                         static_cast<float>(height)),
                             brush.Get());
        brush.Reset();
        if (FAILED(target.CreateSolidColorBrush(D2D1::ColorF(0xD1D5DB),
                                                brush.GetAddressOf()))) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        target.DrawLine(D2D1::Point2F(0.0f, static_cast<float>(height) - 1.0f),
                        D2D1::Point2F(static_cast<float>(width),
                                      static_cast<float>(height) - 1.0f),
                        brush.Get(), 1.0f);
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
