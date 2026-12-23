// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_SCROLL_VIEW_IMPL_HPP_
#define VIEW_FERRY_SCROLL_VIEW_IMPL_HPP_

#include <view_ferry/scroll_view.hpp>

#include "control_backend.hpp"

struct view_ferry::ScrollView::Impl {
    struct ContentRequest;
    struct ContentSizeRequest;
    struct OffsetRequest;
    struct ViewportRequest;

    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    Control* content = nullptr;
    ControlSize extent = {0, 0};
    ControlPosition offset = {0, 0};
    std::uint64_t content_generation = 0;

    ControlSize viewport() const noexcept;
    ControlPosition clamp(ControlPosition value) const noexcept;
    ErrorCode apply_geometry() noexcept;
    ErrorCode publish_state() noexcept;
    void refresh() noexcept;
};

#endif  // VIEW_FERRY_SCROLL_VIEW_IMPL_HPP_
