// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_TOGGLE_SWITCH_HPP_
#define VIEW_FERRY_TOGGLE_SWITCH_HPP_

#include <view_ferry/control.hpp>

namespace view_ferry {
    class ToggleSwitch;
}

class view_ferry::ToggleSwitch : public view_ferry::Control {
public:
    ToggleSwitch() noexcept;
    ~ToggleSwitch() noexcept override;

    ErrorCode set_checked(bool checked) noexcept;
    ErrorCode is_checked(bool& checked) const noexcept;

protected:
    virtual void on_toggled(bool) noexcept {}
    const char* on_observation_type() const noexcept override {
        return "toggle_switch";
    }
    ErrorCode on_observation_attached() noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
    void on_mouse_down(const MouseEvent& event) noexcept override;
    void on_mouse_up(const MouseEvent& event) noexcept override;
    void on_mouse_enter() noexcept override;
    void on_mouse_leave() noexcept override;
    void on_mouse_capture_lost() noexcept override;
    void on_key_down(const KeyEvent& event) noexcept override;
    void on_key_up(const KeyEvent& event) noexcept override;
    void on_cancel_interaction() noexcept override;
};

#endif  // VIEW_FERRY_TOGGLE_SWITCH_HPP_
