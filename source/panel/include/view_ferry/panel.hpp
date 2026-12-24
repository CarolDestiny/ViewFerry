// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_PANEL_HPP_
#define VIEW_FERRY_PANEL_HPP_

#include <cstddef>
#include <view_ferry/control.hpp>
#include <view_ferry/layout.hpp>

namespace view_ferry {
    enum class PanelLayoutMode;
    struct PanelFlowLayout;
    class Panel;
}  // namespace view_ferry

enum class view_ferry::PanelLayoutMode { CONSTRAINTS, ROW, COLUMN, GRID };

struct view_ferry::PanelFlowLayout {
    PanelLayoutMode mode = PanelLayoutMode::CONSTRAINTS;
    LayoutInsets padding;
    int gap = -1;
    unsigned int columns = 2;
    int collapse_below = 0;
};

class view_ferry::Panel : public view_ferry::Control {
public:
    Panel() noexcept;
    ~Panel() noexcept override;

    ErrorCode set_flow_layout(const PanelFlowLayout& layout) noexcept;

    // Registers a borrowed child in insertion order.
    ErrorCode add_child(Control& child, const LayoutConstraints& constraints =
                                            LayoutConstraints()) noexcept;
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
    ErrorCode on_measure(int available_width,
                         ControlSize& result) const noexcept override;
    ErrorCode on_layout() noexcept override;
    ErrorCode on_observation_attached() noexcept override;
    void on_destroy() noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
};

#endif  // VIEW_FERRY_PANEL_HPP_
