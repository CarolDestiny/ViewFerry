// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_TOOLBAR_HPP_
#define VIEW_FERRY_TOOLBAR_HPP_

#include <cstddef>

#include <view_ferry/control.hpp>
#include <view_ferry/layout.hpp>

namespace view_ferry {
    class Toolbar;
}

class view_ferry::Toolbar : public view_ferry::Control {
public:
    Toolbar() noexcept;
    ~Toolbar() noexcept override;

    ErrorCode add_item(Control& item,
                       const LayoutConstraints& constraints) noexcept;
    ErrorCode remove_item(Control& item) noexcept;
    ErrorCode set_item_layout(Control& item,
                              const LayoutConstraints& constraints) noexcept;
    ErrorCode item_count(std::size_t& result) const noexcept;
    ErrorCode relayout() noexcept;

protected:
    bool on_tab_stop() const noexcept override { return false; }
    const char* on_observation_type() const noexcept override {
        return "toolbar";
    }
    ErrorCode on_observation_attached() noexcept override;
    ErrorCode on_layout() noexcept override;
    void on_destroy() noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
};

#endif  // VIEW_FERRY_TOOLBAR_HPP_
