// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_LAYOUT_HPP_
#define VIEW_FERRY_LAYOUT_HPP_

#include <limits>
#include <view_ferry/error.hpp>

namespace view_ferry {
    enum class LayoutValueKind;
    enum class LayoutAlignment;
    struct LayoutValue;
    struct LayoutInsets;
    struct LayoutSize;
    struct LayoutRect;
    struct LayoutConstraints;

    LayoutValue layout_auto() noexcept;
    LayoutValue layout_pixels(float value) noexcept;
    LayoutValue layout_percent(float value) noexcept;
    LayoutValue layout_stretch() noexcept;
    LayoutValue layout_stretch(float weight) noexcept;
    LayoutValue layout_content() noexcept;
    ErrorCode layout_validate(const LayoutConstraints& constraints) noexcept;
    ErrorCode layout_resolve(const LayoutRect& parent,
                             const LayoutConstraints& constraints,
                             LayoutRect& result) noexcept;
    ErrorCode layout_resolve(const LayoutRect& parent,
                             const LayoutConstraints& constraints,
                             const LayoutSize& content,
                             LayoutRect& result) noexcept;
}  // namespace view_ferry

enum class view_ferry::LayoutValueKind {
    AUTO,
    PIXELS,
    PERCENT,
    STRETCH,
    CONTENT,
};

enum class view_ferry::LayoutAlignment { START, CENTER, END, STRETCH };

struct view_ferry::LayoutValue {
    constexpr LayoutValue(LayoutValueKind kind = LayoutValueKind::AUTO,
                          float value = 0.0f) noexcept
        : kind(kind), value(value) {}

    LayoutValueKind kind;
    float value;
};

struct view_ferry::LayoutInsets {
    constexpr LayoutInsets(int left = 0, int top = 0, int right = 0,
                           int bottom = 0) noexcept
        : left(left), top(top), right(right), bottom(bottom) {}

    int left;
    int top;
    int right;
    int bottom;
};

struct view_ferry::LayoutSize {
    constexpr LayoutSize(int width = 0, int height = 0) noexcept
        : width(width), height(height) {}

    int width;
    int height;
};

struct view_ferry::LayoutRect {
    constexpr LayoutRect(int x = 0, int y = 0, int width = 0,
                         int height = 0) noexcept
        : x(x), y(y), width(width), height(height) {}

    int x;
    int y;
    int width;
    int height;
};

struct view_ferry::LayoutConstraints {
    LayoutConstraints() noexcept = default;
    LayoutConstraints(LayoutValue left, LayoutValue top = {},
                      LayoutValue right = {}, LayoutValue bottom = {},
                      LayoutValue width = {}, LayoutValue height = {}) noexcept
        : left(left),
          top(top),
          right(right),
          bottom(bottom),
          width(width),
          height(height) {}

    LayoutValue left;
    LayoutValue top;
    LayoutValue right;
    LayoutValue bottom;
    LayoutValue width;
    LayoutValue height;
    LayoutInsets margin;
    int min_width = 0;
    int min_height = 0;
    int max_width = (std::numeric_limits<int>::max)();
    int max_height = (std::numeric_limits<int>::max)();
    LayoutAlignment horizontal_alignment = LayoutAlignment::STRETCH;
    LayoutAlignment vertical_alignment = LayoutAlignment::STRETCH;
};

#endif  // VIEW_FERRY_LAYOUT_HPP_
