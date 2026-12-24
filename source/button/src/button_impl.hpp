// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_BUTTON_IMPL_HPP_
#define VIEW_FERRY_BUTTON_IMPL_HPP_

#include <view_ferry/button.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <dwrite.h>
#endif

struct view_ferry::Button::Impl {
    struct TextRequest;
    enum class Press { NONE, MOUSE, SPACE, ENTER };

    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}
    control_detail::Backend& host;
    std::string label;
    Press press = Press::NONE;
    bool hovered = false;

    void refresh() noexcept;
    ErrorCode publish_text() noexcept;
    void publish_click() noexcept;
    bool active() const noexcept;
    static Press key(unsigned int code) noexcept;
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

#endif  // VIEW_FERRY_BUTTON_IMPL_HPP_
