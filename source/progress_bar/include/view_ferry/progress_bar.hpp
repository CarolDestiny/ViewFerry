// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_PROGRESS_BAR_HPP_
#define VIEW_FERRY_PROGRESS_BAR_HPP_

#include <view_ferry/control.hpp>

namespace view_ferry {
    class ProgressBar;
}

class view_ferry::ProgressBar : public view_ferry::Control {
public:
    ProgressBar() noexcept;
    ~ProgressBar() noexcept override;

    ErrorCode set_range(unsigned int minimum, unsigned int maximum) noexcept;
    ErrorCode range(unsigned int& minimum,
                    unsigned int& maximum) const noexcept;
    ErrorCode set_value(unsigned int value) noexcept;
    ErrorCode value(unsigned int& result) const noexcept;

protected:
    bool on_tab_stop() const noexcept override { return false; }
    const char* on_observation_type() const noexcept override {
        return "progress_bar";
    }
    ErrorCode on_observation_attached() noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
};

#endif  // VIEW_FERRY_PROGRESS_BAR_HPP_
