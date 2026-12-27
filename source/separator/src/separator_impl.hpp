// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_SEPARATOR_IMPL_HPP_
#define VIEW_FERRY_SEPARATOR_IMPL_HPP_

#include <view_ferry/separator.hpp>

#include "control_backend.hpp"

struct view_ferry::Separator::Impl {
    struct OrientationRequest;

    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    SeparatorOrientation value = SeparatorOrientation::HORIZONTAL;

    void refresh() noexcept;
    ErrorCode publish_orientation() noexcept;
#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
#elif defined(VIEW_FERRY_X11)
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif
};

#endif  // VIEW_FERRY_SEPARATOR_IMPL_HPP_
