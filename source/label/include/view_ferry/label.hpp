// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_LABEL_HPP_
#define VIEW_FERRY_LABEL_HPP_

#include <string>
#include <view_ferry/control.hpp>

namespace view_ferry {
    class Label;
}  // namespace view_ferry

class view_ferry::Label : public view_ferry::Control {
public:
    Label() noexcept;
    ~Label() noexcept override;

    ErrorCode set_text(const std::string& text) noexcept;
    ErrorCode text(std::string& result) const noexcept;

protected:
    bool on_tab_stop() const noexcept override { return false; }
    const char* on_observation_type() const noexcept override {
        return "label";
    }
    ErrorCode on_observation_attached() noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
};

#endif  // VIEW_FERRY_LABEL_HPP_
