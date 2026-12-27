// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_BUTTON_HPP_
#define VIEW_FERRY_BUTTON_HPP_

#include <string>
#include <view_ferry/control.hpp>

namespace view_ferry {
    class Button;
    struct ButtonClickEvent;
    enum class ButtonClickSource;
}  // namespace view_ferry

enum class view_ferry::ButtonClickSource { MOUSE, KEYBOARD, CONTROLLER, AGENT };

struct view_ferry::ButtonClickEvent {
    ButtonClickSource source;
};

class view_ferry::Button : public view_ferry::Control {
public:
    Button() noexcept;
    ~Button() noexcept override;

    ErrorCode set_text(const std::string& text) noexcept;
    ErrorCode text(std::string& result) const noexcept;

protected:
    // Escape on a focused control, separate from automatic press cleanup.
    virtual void on_cancel() noexcept {}
    ErrorCode on_measure(int available_width,
                         ControlSize& result) const noexcept override;
    // Called on the owner UI thread after local release or an authorized click.
    virtual void on_click(const ButtonClickEvent& event) noexcept;
    const char* on_observation_type() const noexcept override {
        return "button";
    }
    ErrorCode on_observation_attached() noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept final;
    void on_mouse_down(const MouseEvent& event) noexcept final;
    void on_mouse_up(const MouseEvent& event) noexcept final;
    void on_mouse_enter() noexcept final;
    void on_mouse_leave() noexcept final;
    void on_mouse_capture_lost() noexcept final;
    void on_key_down(const KeyEvent& event) noexcept final;
    void on_key_up(const KeyEvent& event) noexcept final;
    void on_cancel_interaction() noexcept final;
};

#endif  // VIEW_FERRY_BUTTON_HPP_
