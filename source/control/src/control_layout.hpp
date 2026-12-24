// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_CONTROL_LAYOUT_HPP_
#define VIEW_FERRY_CONTROL_LAYOUT_HPP_

#include <view_ferry/control.hpp>
#include <view_ferry/layout.hpp>

namespace view_ferry {
    namespace control_detail {
        inline ErrorCode resolve_child(Control& child, const LayoutRect& parent,
                                       const LayoutConstraints& constraints,
                                       LayoutRect& result) noexcept {
            if (constraints.width.kind != LayoutValueKind::CONTENT &&
                constraints.height.kind != LayoutValueKind::CONTENT) {
                return layout_resolve(parent, constraints, result);
            }
            // Resolve the wrapping width including anchors, margins and bounds.
            auto probe = constraints;
            if (probe.width.kind == LayoutValueKind::CONTENT) {
                probe.width = layout_stretch();
            }
            LayoutRect slot;
            auto status = layout_resolve(parent, probe, {}, slot);
            if (status != ErrorCode::SUCCESS || slot.width <= 0) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            ControlSize desired = {};
            status = child.measure(slot.width, desired);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            return layout_resolve(parent, constraints,
                                  {desired.width, desired.height}, result);
        }
    }  // namespace control_detail
}  // namespace view_ferry
#endif  // VIEW_FERRY_CONTROL_LAYOUT_HPP_
