// SPDX-License-Identifier: Apache-2.0
#ifndef VIEW_FERRY_LAYOUT_HPP_
#define VIEW_FERRY_LAYOUT_HPP_
#include <view_ferry/error.hpp>
namespace view_ferry {
    enum class LayoutValueKind;
    struct LayoutValue;
    struct LayoutRect;
    struct LayoutConstraints;
    LayoutValue layout_auto() noexcept;
    LayoutValue layout_pixels(float value) noexcept;
    LayoutValue layout_percent(float value) noexcept;
    LayoutValue layout_stretch() noexcept;
    ErrorCode layout_resolve(const LayoutRect& parent,
                             const LayoutConstraints& constraints,
                             LayoutRect& result) noexcept;
}  // namespace view_ferry
enum class view_ferry::LayoutValueKind {
    AUTO,
    PIXELS,
    PERCENT,
    STRETCH,
};
struct view_ferry::LayoutValue {
    LayoutValueKind kind = LayoutValueKind::AUTO;
    float value = 0.0f;
};
struct view_ferry::LayoutRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};
struct view_ferry::LayoutConstraints {
    LayoutValue left;
    LayoutValue top;
    LayoutValue right;
    LayoutValue bottom;
    LayoutValue width;
    LayoutValue height;
};
#endif  // VIEW_FERRY_LAYOUT_HPP_
