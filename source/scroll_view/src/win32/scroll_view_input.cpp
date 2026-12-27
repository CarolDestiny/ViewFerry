// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <climits>
#include <cstdint>

#include "../scroll_view_impl.hpp"

namespace view_ferry {
    bool ScrollView::on_mouse_wheel(int delta) noexcept {
        auto& state = *impl_;
        if (!delta || state.updating || !state.content) {
            return false;
        }
        const int bottom = state.clamp({state.offset.x, INT_MAX}).y;
        if ((delta > 0 && state.offset.y == 0) ||
            (delta < 0 && state.offset.y == bottom)) {
            state.wheel_remainder = 0;
            return false;
        }
        UINT lines = 3;
        (void)SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
        if (lines == 0) {
            state.wheel_remainder = 0;
            return false;
        }
        const auto accumulated =
            static_cast<std::int64_t>(state.wheel_remainder) + delta;
        const auto notches = accumulated / WHEEL_DELTA;
        state.wheel_remainder = static_cast<int>(accumulated % WHEEL_DELTA);
        if (notches == 0) {
            return true;
        }
        const auto line_height = std::max<std::int64_t>(
            12, static_cast<std::int64_t>(state.host.theme.spacing) * 2);
        const auto step =
            lines == WHEEL_PAGESCROLL
                ? state.viewport().height
                : std::min<std::int64_t>(
                      INT_MAX,
                      std::min<std::int64_t>(INT_MAX, line_height) * lines);
        const auto requested = state.offset.y - step * notches;
        const auto next = std::max<std::int64_t>(
            0, std::min<std::int64_t>(bottom, requested));
        return state.set_offset({state.offset.x, static_cast<int>(next)}) ==
               ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
