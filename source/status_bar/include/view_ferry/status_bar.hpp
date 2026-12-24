// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_STATUS_BAR_HPP_
#define VIEW_FERRY_STATUS_BAR_HPP_

#include <string>

#include <view_ferry/control.hpp>

namespace view_ferry {
    class StatusBar;
}

class view_ferry::StatusBar : public view_ferry::Control {
public:
    StatusBar() noexcept;
    ~StatusBar() noexcept override;

    ErrorCode set_text(const std::string& text) noexcept;
    ErrorCode text(std::string& result) const noexcept;
    ErrorCode set_progress(unsigned int progress) noexcept;
    ErrorCode progress(unsigned int& result) const noexcept;
    ErrorCode set_progress_visible(bool visible) noexcept;
    ErrorCode is_progress_visible(bool& visible) const noexcept;

protected:
    ErrorCode on_measure(int available_width,
                         ControlSize& result) const noexcept override;
    bool on_tab_stop() const noexcept override { return false; }
    const char* on_observation_type() const noexcept override {
        return "status_bar";
    }
    ErrorCode on_observation_attached() noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
};

#endif  // VIEW_FERRY_STATUS_BAR_HPP_
