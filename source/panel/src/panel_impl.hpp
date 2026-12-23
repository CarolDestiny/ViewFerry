// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_PANEL_IMPL_HPP_
#define VIEW_FERRY_PANEL_IMPL_HPP_

#include <vector>

#include <view_ferry/panel.hpp>

#include "control_backend.hpp"

struct view_ferry::Panel::Impl {
    struct ChildRequest;

    struct Child {
        Control* control = nullptr;
        LayoutConstraints constraints;
        bool has_layout = true;
    };

    explicit Impl(Panel& owner, control_detail::Backend& host) noexcept
        : owner(owner), host(host) {}

    Panel& owner;
    control_detail::Backend& host;
    std::vector<Child> children;

    ErrorCode add_child(Control& child,
                        const LayoutConstraints& constraints) noexcept;
    ErrorCode remove_child(Control& child) noexcept;
    ErrorCode set_child_layout(
        Control& child, const LayoutConstraints& constraints) noexcept;
    ErrorCode clear_child_layout(Control& child) noexcept;
    ErrorCode child_count(std::size_t& result) const noexcept;
    ErrorCode relayout() noexcept;
    ErrorCode attach_pending() noexcept;
    bool attached() const noexcept {
#ifdef _WIN32
        return host.owner != nullptr;
#else
        return false;
#endif
    }

private:
    Child* find_child(Control& child) noexcept;
    const Child* find_child(Control& child) const noexcept;
    ErrorCode apply_layout(Child& child) noexcept;
    ErrorCode detach_attached_children() noexcept;
};

#endif  // VIEW_FERRY_PANEL_IMPL_HPP_
