// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include "../menu_impl.hpp"

namespace view_ferry {
    ErrorCode Menu::Impl::paint(Control& control, ID2D1HwndRenderTarget& target,
                                const RECT& client) noexcept {
        auto& state = *static_cast<Menu&>(control).impl_;
        target.Clear(D2D1::ColorF(0xF8FAFC));
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 0 || height <= 0) return ErrorCode::SUCCESS;
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        if (FAILED(target.CreateSolidColorBrush(D2D1::ColorF(0xE2E8F0),
                                                brush.GetAddressOf()))) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        int y = 0;
        for (const auto& item : state.values) {
            if (y >= height) break;
            if (item.kind == MenuItemKind::SEPARATOR) {
                target.DrawLine(D2D1::Point2F(4.0f, static_cast<float>(y + 15)),
                                D2D1::Point2F(static_cast<float>(width - 4),
                                              static_cast<float>(y + 15)),
                                brush.Get(), 1.0f);
            } else {
                const auto row = D2D1::RectF(2.0f, static_cast<float>(y + 2),
                                             static_cast<float>(width - 2),
                                             static_cast<float>(y + 28));
                target.DrawRoundedRectangle(D2D1::RoundedRect(row, 3.0f, 3.0f),
                                            brush.Get(), 1.0f);
            }
            y += 30;
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
