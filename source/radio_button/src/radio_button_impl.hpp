// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_RADIO_BUTTON_IMPL_HPP_
#define VIEW_FERRY_RADIO_BUTTON_IMPL_HPP_

#include <view_ferry/radio_button.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#endif

struct view_ferry::RadioButton::Impl {
    struct TextRequest;
    struct CheckedRequest;
    struct GroupRequest;
    enum class Press { NONE, MOUSE, SPACE, ENTER };

    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    std::string label;
    std::string group;
    bool checked = false;
    bool hovered = false;
    Press press = Press::NONE;

    void refresh() noexcept;
    ErrorCode publish_text() noexcept;
    ErrorCode publish_checked(bool value) noexcept;
    ErrorCode set_checked(bool value) noexcept;
    ErrorCode clear_group_members() noexcept;
    void select_from_input() noexcept;
    bool active() const noexcept;
    static Press key(unsigned int code) noexcept;
#ifdef _WIN32
    Impl* sibling(HWND window) noexcept;
    void select_adjacent(bool reverse) noexcept;
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
    Microsoft::WRL::ComPtr<IDWriteFactory> write_factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format;
    std::uint64_t text_format_revision = 0;
#elif defined(VIEW_FERRY_X11)
    Impl* sibling(control_detail::Backend& candidate) noexcept;
    void select_adjacent(bool reverse) noexcept;
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif
};

#endif  // VIEW_FERRY_RADIO_BUTTON_IMPL_HPP_
