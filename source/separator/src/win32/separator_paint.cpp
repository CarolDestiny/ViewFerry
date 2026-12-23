// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include "../separator_impl.hpp"

namespace view_ferry {
    ErrorCode Separator::Impl::paint(Control& control,
                                     ID2D1HwndRenderTarget& target,
                                     const RECT& client) noexcept {
        auto& state = *static_cast<Separator&>(control).impl_;
        target.Clear(D2D1::ColorF(D2D1::ColorF::White));
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 0 || height <= 0) {
            return ErrorCode::SUCCESS;
        }
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        if (FAILED(target.CreateSolidColorBrush(D2D1::ColorF(0xD1D5DB),
                                                brush.GetAddressOf()))) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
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
