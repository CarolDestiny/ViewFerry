// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_PANEL_IMPL_HPP_
#define VIEW_FERRY_PANEL_IMPL_HPP_

#include <vector>
#include <view_ferry/panel.hpp>

#include "control_backend.hpp"

struct view_ferry::Panel::Impl {
    struct ChildRequest;
    struct LayoutPass;

    struct Child {
        Control* control;
        LayoutConstraints constraints;
        bool has_layout = true;

        Child(Control& value, const LayoutConstraints& layout) noexcept
            : control(&value), constraints(layout) {}
    };

    struct Placement {
        const Child* child;
        LayoutRect rect;
        int measure_width = -1;
        ControlSize measured = {};
    };

    explicit Impl(Panel& owner, control_detail::Backend& host) noexcept;
    ~Impl() noexcept;

    Panel& owner;
    control_detail::Backend& host;
    std::vector<Child> children;
    PanelFlowLayout flow;
    bool busy = false;

    ErrorCode set_flow_layout(const PanelFlowLayout& layout) noexcept;
    ErrorCode add_child(Control& child,
                        const LayoutConstraints& constraints) noexcept;
    ErrorCode remove_child(Control& child) noexcept;
    ErrorCode set_child_layout(Control& child,
                               const LayoutConstraints& constraints) noexcept;
    ErrorCode clear_child_layout(Control& child) noexcept;
    void clear_children() noexcept;
    ErrorCode relayout() noexcept;
    ErrorCode measure(int available_width, ControlSize& result) noexcept;
    ErrorCode attach_pending() noexcept;
#ifdef VIEW_FERRY_X11
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif

private:
    Child* find_child(Control& child) noexcept;
    bool attached() const noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        return host.owner != nullptr;
#else
        return false;
#endif
    }
    ErrorCode layout(ControlSize extent, bool arranging,
                     ControlSize& needed) noexcept;
};

#endif  // VIEW_FERRY_PANEL_IMPL_HPP_
