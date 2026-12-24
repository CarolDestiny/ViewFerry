// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_PROGRESS_BAR_IMPL_HPP_
#define VIEW_FERRY_PROGRESS_BAR_IMPL_HPP_

#include <view_ferry/progress_bar.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <d2d1.h>
#include <wrl/client.h>
#endif

struct view_ferry::ProgressBar::Impl {
    struct RangeRequest;
    struct ValueRequest;

    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    unsigned int minimum = 0;
    unsigned int maximum = 100;
    unsigned int current = 0;

    void refresh() noexcept;
    ErrorCode publish_range() noexcept;
    ErrorCode publish_value() noexcept;

#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
#elif defined(VIEW_FERRY_X11)
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif
};

#endif  // VIEW_FERRY_PROGRESS_BAR_IMPL_HPP_
