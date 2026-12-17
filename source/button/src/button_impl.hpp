// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_BUTTON_IMPL_HPP_
#define VIEW_FERRY_BUTTON_IMPL_HPP_

#include <view_ferry/button.hpp>

#include "control_backend.hpp"

struct view_ferry::Button::Impl {
    struct TextRequest;
    enum class Press { NONE, MOUSE, SPACE, ENTER };

    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}
    control_detail::Backend& host;
    std::string label;
    Press press = Press::NONE;
    bool hovered = false;

    void refresh() noexcept;
    bool active() const noexcept;
    static Press key(unsigned int code) noexcept;
#ifdef _WIN32
    static ErrorCode paint(Control& control, HDC dc,
                           const RECT& client) noexcept;
#endif
};

#endif  // VIEW_FERRY_BUTTON_IMPL_HPP_
