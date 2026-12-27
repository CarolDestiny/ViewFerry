// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cstdint>

#include "scroll_view_impl.hpp"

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
            auto parent_width = parent->size.width;
#ifdef VIEW_FERRY_X11
            parent_width -= parent->child_clip_right_inset;
#endif
            right =
                std::min<std::int64_t>(parent_width, right + node->position.x);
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
