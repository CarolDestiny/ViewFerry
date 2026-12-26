// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_WIN32_CONTROL_BACKGROUND_HPP_
#define VIEW_FERRY_WIN32_CONTROL_BACKGROUND_HPP_

#include <windows.h>

#include <cstdint>
#include <view_ferry/error.hpp>

namespace view_ferry {
    namespace control_detail {
        inline ErrorCode paint_flat_background(HDC dc, const RECT& dirty,
                                               std::uint32_t color) noexcept {
            const auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
            if (!brush || SetDCBrushColor(dc, RGB(color >> 16, color >> 8,
                                                  color)) == CLR_INVALID) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            // The paint DC clips to the update region and excludes children.
            return FillRect(dc, &dirty, brush)
                       ? ErrorCode::SUCCESS
                       : ErrorCode::WINDOW_OPERATION_FAILED;
        }
    }  // namespace control_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_WIN32_CONTROL_BACKGROUND_HPP_
