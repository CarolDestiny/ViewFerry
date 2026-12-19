// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <limits>
#include <view_ferry/layout.hpp>
namespace view_ferry {
    namespace {
        bool finite(float value) noexcept { return std::isfinite(value) != 0; }
        bool valid_value(const LayoutValue& value, bool dimension) noexcept {
            if (!finite(value.value)) {
                return false;
            }
            if (value.kind == LayoutValueKind::PIXELS && dimension &&
                value.value < 0.0f) {
                return false;
            }
            if (value.kind == LayoutValueKind::PERCENT &&
                (value.value < 0.0f || value.value > 100.0f)) {
                return false;
            }
            if (!dimension && value.kind == LayoutValueKind::STRETCH) {
                return false;
            }
            return value.kind == LayoutValueKind::AUTO ||
                   value.kind == LayoutValueKind::PIXELS ||
                   value.kind == LayoutValueKind::PERCENT ||
                   value.kind == LayoutValueKind::STRETCH;
        }
        bool resolve_value(const LayoutValue& value, int extent,
                           int& result) noexcept {
            float resolved = value.value;
            if (value.kind == LayoutValueKind::PERCENT) {
                resolved = static_cast<float>(extent) * value.value / 100.0f;
            }
            const long long rounded = std::llround(resolved);
            if (rounded < (std::numeric_limits<int>::min)() ||
                rounded > (std::numeric_limits<int>::max)()) {
                return false;
            }
            result = static_cast<int>(rounded);
            return true;
        }
        ErrorCode resolve_axis(int parent_start, int parent_extent,
                               const LayoutValue& start_value,
                               const LayoutValue& end_value,
                               const LayoutValue& size_value, int& start,
                               int& size) noexcept {
            const bool has_start = start_value.kind != LayoutValueKind::AUTO;
            const bool has_end = end_value.kind != LayoutValueKind::AUTO;
            const bool wants_fill = size_value.kind == LayoutValueKind::AUTO ||
                                    size_value.kind == LayoutValueKind::STRETCH;
            int start_offset = 0;
            int end_offset = 0;
            if (has_start &&
                !resolve_value(start_value, parent_extent, start_offset)) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            if (has_end &&
                !resolve_value(end_value, parent_extent, end_offset)) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            if (wants_fill) {
                const long long margins = static_cast<long long>(start_offset) +
                                          static_cast<long long>(end_offset);
                if (margins > parent_extent) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                const long long resolved_size =
                    static_cast<long long>(parent_extent) - margins;
                const long long resolved_start =
                    static_cast<long long>(parent_start) + start_offset;
                if (resolved_start < (std::numeric_limits<int>::min)() ||
                    resolved_start > (std::numeric_limits<int>::max)() ||
                    resolved_size > (std::numeric_limits<int>::max)()) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                size = static_cast<int>(resolved_size);
                start = static_cast<int>(resolved_start);
                return ErrorCode::SUCCESS;
            }
            if (!resolve_value(size_value, parent_extent, size) || size < 0) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            if (has_start) {
                const long long resolved_start =
                    static_cast<long long>(parent_start) + start_offset;
                if (resolved_start < (std::numeric_limits<int>::min)() ||
                    resolved_start > (std::numeric_limits<int>::max)()) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                start = static_cast<int>(resolved_start);
            } else if (has_end) {
                const long long resolved_start =
                    static_cast<long long>(parent_start) + parent_extent -
                    end_offset - size;
                if (resolved_start < (std::numeric_limits<int>::min)() ||
                    resolved_start > (std::numeric_limits<int>::max)()) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                start = static_cast<int>(resolved_start);
            } else {
                start = parent_start;
            }
            return ErrorCode::SUCCESS;
        }
    }  // namespace
    LayoutValue layout_auto() noexcept { return {LayoutValueKind::AUTO, 0.0f}; }
    LayoutValue layout_pixels(float value) noexcept {
        return {LayoutValueKind::PIXELS, value};
    }
    LayoutValue layout_percent(float value) noexcept {
        return {LayoutValueKind::PERCENT, value};
    }
    LayoutValue layout_stretch() noexcept {
        return {LayoutValueKind::STRETCH, 0.0f};
    }
    ErrorCode layout_resolve(const LayoutRect& parent,
                             const LayoutConstraints& constraints,
                             LayoutRect& result) noexcept {
        if (parent.width < 0 || parent.height < 0 ||
            !valid_value(constraints.left, false) ||
            !valid_value(constraints.top, false) ||
            !valid_value(constraints.right, false) ||
            !valid_value(constraints.bottom, false) ||
            !valid_value(constraints.width, true) ||
            !valid_value(constraints.height, true)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        LayoutRect next;
        ErrorCode error = resolve_axis(parent.x, parent.width, constraints.left,
                                       constraints.right, constraints.width,
                                       next.x, next.width);
        if (error != ErrorCode::SUCCESS) {
            return error;
        }
        error = resolve_axis(parent.y, parent.height, constraints.top,
                             constraints.bottom, constraints.height, next.y,
                             next.height);
        if (error != ErrorCode::SUCCESS) {
            return error;
        }
        result = next;
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
