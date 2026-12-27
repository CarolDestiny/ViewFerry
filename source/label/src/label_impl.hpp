// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_LABEL_IMPL_HPP_
#define VIEW_FERRY_LABEL_IMPL_HPP_

#include <view_ferry/label.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <dwrite.h>
#endif

struct view_ferry::Label::Impl {
    struct TextRequest;
    struct StyleRequest;

    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    std::string value;
    LabelStyle style = LabelStyle::BODY;
    float font_size() const noexcept;

    void refresh() noexcept;
    ErrorCode publish_text() noexcept;
    ErrorCode publish_style(LabelStyle next) noexcept;
#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
    Microsoft::WRL::ComPtr<IDWriteFactory> write_factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format;
    std::uint64_t text_format_revision = 0;
    float text_format_size = 0.0f;
#elif defined(VIEW_FERRY_X11)
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif
};

#endif  // VIEW_FERRY_LABEL_IMPL_HPP_
