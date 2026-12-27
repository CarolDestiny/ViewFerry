// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_TOGGLE_SWITCH_IMPL_HPP_
#define VIEW_FERRY_TOGGLE_SWITCH_IMPL_HPP_

#include <view_ferry/toggle_switch.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <d2d1.h>
#endif

struct view_ferry::ToggleSwitch::Impl {
    struct CheckedRequest;
    enum class Press { NONE, MOUSE, SPACE, ENTER };

    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    bool checked = false;
    bool hovered = false;
    Press press = Press::NONE;

    void refresh() noexcept;
    ErrorCode publish_checked(bool value) noexcept;
    ErrorCode set_checked(bool value) noexcept;
    void toggle_from_input() noexcept;
    bool active() const noexcept;
    static Press key(unsigned int code) noexcept;
#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
#elif defined(VIEW_FERRY_X11)
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif
};

#endif  // VIEW_FERRY_TOGGLE_SWITCH_IMPL_HPP_
