// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_TOOLBAR_IMPL_HPP_
#define VIEW_FERRY_TOOLBAR_IMPL_HPP_

#include <vector>

#include <view_ferry/toolbar.hpp>

#include "control_backend.hpp"

struct view_ferry::Toolbar::Impl {
    struct ItemRequest;

    struct Item {
        Control* control = nullptr;
        LayoutConstraints constraints;
        bool has_layout = true;
    };

    explicit Impl(Toolbar& owner, control_detail::Backend& host) noexcept
        : owner(owner), host(host) {}

    Toolbar& owner;
    control_detail::Backend& host;
    std::vector<Item> items;

    ErrorCode add_item(Control& item,
                       const LayoutConstraints& constraints) noexcept;
    ErrorCode remove_item(Control& item) noexcept;
    ErrorCode set_item_layout(Control& item,
                              const LayoutConstraints& constraints) noexcept;
    ErrorCode item_count(std::size_t& result) const noexcept;
    ErrorCode relayout() noexcept;
    ErrorCode attach_pending() noexcept;
    bool attached() const noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        return host.owner != nullptr;
#else
        return false;
#endif
    }

#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
#elif defined(VIEW_FERRY_X11)
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif

private:
    Item* find_item(Control& item) noexcept;
    ErrorCode apply_layout(Item& item) noexcept;
};

#endif  // VIEW_FERRY_TOOLBAR_IMPL_HPP_
