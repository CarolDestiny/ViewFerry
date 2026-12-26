// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_RADIO_BUTTON_HPP_
#define VIEW_FERRY_RADIO_BUTTON_HPP_

#include <string>
#include <view_ferry/control.hpp>

namespace view_ferry {
    class RadioButton;
}

class view_ferry::RadioButton : public view_ferry::Control {
public:
    RadioButton() noexcept;
    ~RadioButton() noexcept override;

    ErrorCode set_text(const std::string& text) noexcept;
    ErrorCode text(std::string& result) const noexcept;
    ErrorCode set_checked(bool checked) noexcept;
    ErrorCode is_checked(bool& checked) const noexcept;
    ErrorCode set_group(const std::string& group) noexcept;
    ErrorCode group(std::string& result) const noexcept;

protected:
    virtual void on_selected() noexcept {}
    ErrorCode on_measure(int available_width,
                         ControlSize& result) const noexcept override;
    const char* on_observation_type() const noexcept override {
        return "radio_button";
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

#endif  // VIEW_FERRY_RADIO_BUTTON_HPP_
