// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_STATUS_BAR_IMPL_HPP_
#define VIEW_FERRY_STATUS_BAR_IMPL_HPP_

#include <view_ferry/status_bar.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#endif

struct view_ferry::StatusBar::Impl {
    struct TextRequest;
    struct ProgressRequest;
    struct VisibilityRequest;

    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    std::string value;
    unsigned int progress_value = 0;
    bool progress_visible = false;

    void refresh() noexcept;
    ErrorCode publish_state() noexcept;

#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
    Microsoft::WRL::ComPtr<IDWriteFactory> write_factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format;
    std::uint64_t text_format_revision = 0;
#elif defined(VIEW_FERRY_X11)
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif
};

#endif  // VIEW_FERRY_STATUS_BAR_IMPL_HPP_
