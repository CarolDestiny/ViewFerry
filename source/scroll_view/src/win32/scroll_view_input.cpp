// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <climits>
#include <cstdint>

#include "../scroll_view_impl.hpp"

namespace view_ferry {
    namespace {
        int reveal_axis(std::int64_t start, std::int64_t end, int extent,
                        int offset) noexcept {
            const auto far_edge = static_cast<std::int64_t>(offset) + extent;
            const auto latest = end - extent;
            if (end - start > extent) {
                // For an oversized descendant, keep the current offset when
                // the descendant already covers the viewport.
                return static_cast<int>(
                    std::max(start, std::min<std::int64_t>(offset, latest)));
            }
            if (start < offset) {
                return static_cast<int>(start);
            }
            if (end > far_edge) {
                return static_cast<int>(latest);
            }
            return offset;
        }
    }  // namespace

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

    void ScrollView::on_descendant_focus(Control& target) noexcept {
        auto& state = *impl_;
        if (state.updating || !state.content) {
            return;
        }
        const auto* content = control_detail::Backend::get(*state.content);
        const auto* node = control_detail::Backend::get(target);
        if (!content || !node || content->parent != &state.host) {
            return;
        }
        std::int64_t left = 0;
        std::int64_t top = 0;
        std::int64_t right = node->size.width;
        std::int64_t bottom = node->size.height;
        // Map the focus rectangle through its ancestors. Clip it to nested
        // viewports before the outer ScrollView runs.
        while (node != content) {
            const auto* parent = node->parent;
            if (!parent || parent == &state.host) {
                return;
            }
            left = std::max<std::int64_t>(0, left + node->position.x);
            top = std::max<std::int64_t>(0, top + node->position.y);
            right = std::min<std::int64_t>(parent->size.width,
                                           right + node->position.x);
            bottom = std::min<std::int64_t>(parent->size.height,
                                            bottom + node->position.y);
            if (right <= left || bottom <= top) {
                return;
            }
            node = parent;
        }
        const auto viewport = state.viewport();
        (void)state.set_offset(
            {reveal_axis(left, right, viewport.width, state.offset.x),
             reveal_axis(top, bottom, viewport.height, state.offset.y)});
    }
}  // namespace view_ferry
