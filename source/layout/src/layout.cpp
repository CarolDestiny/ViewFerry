// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <view_ferry/layout.hpp>

namespace view_ferry {
    namespace {
        bool valid_value(const LayoutValue& value, bool dimension) noexcept {
            if (!std::isfinite(value.value)) {
                return false;
            }
            switch (value.kind) {
                case LayoutValueKind::AUTO:
                    return true;
                case LayoutValueKind::PIXELS:
                    return (!dimension || value.value >= 0.0f) &&
                           std::round(static_cast<double>(value.value)) >=
                               (std::numeric_limits<int>::min)() &&
                           std::round(static_cast<double>(value.value)) <=
                               (std::numeric_limits<int>::max)();
                case LayoutValueKind::PERCENT:
                    return value.value >= 0.0f && value.value <= 100.0f;
                case LayoutValueKind::STRETCH:
                    return dimension && value.value >= 0.0f;
                case LayoutValueKind::CONTENT:
                    return dimension;
            }
            return false;
        }

        bool valid_alignment(LayoutAlignment value) noexcept {
            return value == LayoutAlignment::STRETCH ||
                   value == LayoutAlignment::START ||
                   value == LayoutAlignment::CENTER ||
                   value == LayoutAlignment::END;
        }

        int resolve_value(LayoutValue value, int extent) noexcept {
            const double resolved =
                value.kind == LayoutValueKind::PERCENT
                    ? static_cast<double>(extent) * value.value / 100.0
                    : value.value;
            return static_cast<int>(std::round(resolved));
        }

        struct Axis {
            int origin;
            int extent;
            LayoutValue start;
            LayoutValue end;
            LayoutValue dimension;
            int margin_start;
            int margin_end;
            int minimum;
            int maximum;
            LayoutAlignment alignment;
            int content;
        };

        ErrorCode resolve_axis(const Axis& axis, bool allow_collapse,
                               int& start, int& size) noexcept {
            const bool has_start = axis.start.kind != LayoutValueKind::AUTO;
            const bool has_end = axis.end.kind != LayoutValueKind::AUTO;
            const bool fill = axis.dimension.kind == LayoutValueKind::AUTO ||
                              axis.dimension.kind == LayoutValueKind::STRETCH;
            const std::int64_t start_offset =
                static_cast<std::int64_t>(axis.margin_start) +
                (has_start ? resolve_value(axis.start, axis.extent) : 0);
            const std::int64_t end_offset =
                static_cast<std::int64_t>(axis.margin_end) +
                (has_end ? resolve_value(axis.end, axis.extent) : 0);
            const std::int64_t available =
                axis.extent - start_offset - end_offset;
            std::int64_t wanted = axis.content;
            if (fill) {
                if (available < 0 && !allow_collapse) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                // Preserve the original overflow result for legacy callers.
                if (available > (std::numeric_limits<int>::max)() &&
                    !allow_collapse) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                wanted = std::max<std::int64_t>(0, available);
            } else if (axis.dimension.kind != LayoutValueKind::CONTENT) {
                wanted = resolve_value(axis.dimension, axis.extent);
            }
            const auto bounded = std::max<std::int64_t>(
                axis.minimum, std::min<std::int64_t>(axis.maximum, wanted));
            std::int64_t offset = start_offset;
            if ((has_end && !has_start) ||
                (has_end == has_start &&
                 axis.alignment == LayoutAlignment::END)) {
                offset += available - bounded;
            } else if (has_end == has_start &&
                       axis.alignment == LayoutAlignment::CENTER) {
                offset += (available - bounded) / 2;
            }
            const auto origin = axis.origin + offset;
            if (origin < (std::numeric_limits<int>::min)() ||
                origin > (std::numeric_limits<int>::max)()) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            start = static_cast<int>(origin);
            size = static_cast<int>(bounded);
            return ErrorCode::SUCCESS;
        }

        ErrorCode resolve(const LayoutRect& parent,
                          const LayoutConstraints& constraints,
                          const LayoutSize& content, bool allow_collapse,
                          LayoutRect& result) noexcept {
            if (parent.width < 0 || parent.height < 0 || content.width < 0 ||
                content.height < 0 ||
                layout_validate(constraints) != ErrorCode::SUCCESS) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            LayoutRect next;
            auto status =
                resolve_axis({parent.x, parent.width, constraints.left,
                              constraints.right, constraints.width,
                              constraints.margin.left, constraints.margin.right,
                              constraints.min_width, constraints.max_width,
                              constraints.horizontal_alignment, content.width},
                             allow_collapse, next.x, next.width);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            status =
                resolve_axis({parent.y, parent.height, constraints.top,
                              constraints.bottom, constraints.height,
                              constraints.margin.top, constraints.margin.bottom,
                              constraints.min_height, constraints.max_height,
                              constraints.vertical_alignment, content.height},
                             allow_collapse, next.y, next.height);
            if (status == ErrorCode::SUCCESS) {
                result = next;
            }
            return status;
        }
    }  // namespace

    LayoutValue layout_auto() noexcept { return {}; }
    LayoutValue layout_pixels(float value) noexcept {
        return {LayoutValueKind::PIXELS, value};
    }
    LayoutValue layout_percent(float value) noexcept {
        return {LayoutValueKind::PERCENT, value};
    }
    LayoutValue layout_stretch() noexcept { return layout_stretch(1.0f); }
    LayoutValue layout_stretch(float weight) noexcept {
        return {LayoutValueKind::STRETCH, weight};
    }
    LayoutValue layout_content() noexcept {
        return {LayoutValueKind::CONTENT, 0.0f};
    }

    ErrorCode layout_validate(const LayoutConstraints& c) noexcept {
        const bool valid =
            valid_value(c.left, false) && valid_value(c.right, false) &&
            valid_value(c.top, false) && valid_value(c.bottom, false) &&
            valid_value(c.width, true) && valid_value(c.height, true) &&
            c.margin.left >= 0 && c.margin.top >= 0 && c.margin.right >= 0 &&
            c.margin.bottom >= 0 && c.min_width >= 0 && c.min_height >= 0 &&
            c.max_width >= c.min_width && c.max_height >= c.min_height &&
            valid_alignment(c.horizontal_alignment) &&
            valid_alignment(c.vertical_alignment);
        return valid ? ErrorCode::SUCCESS : ErrorCode::INVALID_ARGUMENT;
    }

    ErrorCode layout_resolve(const LayoutRect& parent,
                             const LayoutConstraints& constraints,
                             LayoutRect& result) noexcept {
        return resolve(parent, constraints, {}, false, result);
    }

    ErrorCode layout_resolve(const LayoutRect& parent,
                             const LayoutConstraints& constraints,
                             const LayoutSize& content,
                             LayoutRect& result) noexcept {
        return resolve(parent, constraints, content, true, result);
    }
}  // namespace view_ferry
