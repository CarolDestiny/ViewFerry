// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_PANEL_HPP_
#define VIEW_FERRY_PANEL_HPP_

#include <cstddef>

#include <view_ferry/control.hpp>
#include <view_ferry/layout.hpp>

namespace view_ferry {
    class Panel;
}

class view_ferry::Panel : public view_ferry::Control {
public:
    Panel() noexcept;
    ~Panel() noexcept override;

    // Registers a borrowed child and its layout constraints.
    ErrorCode add_child(Control& child,
                        const LayoutConstraints& constraints) noexcept;
    ErrorCode remove_child(Control& child) noexcept;
    ErrorCode set_child_layout(Control& child,
                               const LayoutConstraints& constraints) noexcept;
    ErrorCode clear_child_layout(Control& child) noexcept;
    ErrorCode child_count(std::size_t& result) const noexcept;
    ErrorCode relayout() noexcept;

protected:
    bool on_tab_stop() const noexcept override { return false; }
    const char* on_observation_type() const noexcept override {
        return "panel";
    }
    ErrorCode on_observation_attached() noexcept override;
    void on_destroy() noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
};

#endif  // VIEW_FERRY_PANEL_HPP_
