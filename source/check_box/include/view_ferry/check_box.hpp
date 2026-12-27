// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_CHECK_BOX_HPP_
#define VIEW_FERRY_CHECK_BOX_HPP_

#include <string>
#include <view_ferry/control.hpp>

namespace view_ferry {
    class CheckBox;
}

class view_ferry::CheckBox : public view_ferry::Control {
public:
    CheckBox() noexcept;
    ~CheckBox() noexcept override;

    ErrorCode set_text(const std::string& text) noexcept;
    ErrorCode text(std::string& result) const noexcept;
    ErrorCode set_checked(bool checked) noexcept;
    ErrorCode is_checked(bool& checked) const noexcept;

protected:
    virtual void on_toggled(bool) noexcept {}
    // Escape on a focused control, separate from automatic press cleanup.
    virtual void on_cancel() noexcept {}
    ErrorCode on_measure(int available_width,
                         ControlSize& result) const noexcept override;
    const char* on_observation_type() const noexcept override {
        return "check_box";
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

#endif  // VIEW_FERRY_CHECK_BOX_HPP_
