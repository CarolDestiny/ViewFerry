// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_SLIDER_HPP_
#define VIEW_FERRY_SLIDER_HPP_

#include <view_ferry/control.hpp>

namespace view_ferry {
    enum class SliderOrientation;
    class Slider;
}  // namespace view_ferry

enum class view_ferry::SliderOrientation {
    HORIZONTAL,
    VERTICAL,
};

class view_ferry::Slider : public view_ferry::Control {
public:
    Slider() noexcept;
    ~Slider() noexcept override;

    ErrorCode set_range(int minimum, int maximum) noexcept;
    ErrorCode range(int& minimum, int& maximum) const noexcept;
    ErrorCode set_step(unsigned int step) noexcept;
    ErrorCode step(unsigned int& result) const noexcept;
    ErrorCode set_value(int value) noexcept;
    ErrorCode value(int& result) const noexcept;
    ErrorCode set_orientation(SliderOrientation orientation) noexcept;
    ErrorCode orientation(SliderOrientation& result) const noexcept;

protected:
    const char* on_observation_type() const noexcept override {
        return "slider";
    }
    ErrorCode on_observation_attached() noexcept override;

    // Called on the UI thread after an input change and its observation commit.
    virtual void on_value_edited(int) noexcept {}

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
    void on_mouse_down(const MouseEvent& event) noexcept override;
    void on_mouse_move(const MouseEvent& event) noexcept override;
    void on_mouse_up(const MouseEvent& event) noexcept override;
    void on_mouse_capture_lost() noexcept override;
    void on_cancel_interaction() noexcept override;
    void on_key_down(const KeyEvent& event) noexcept override;
};

#endif  // VIEW_FERRY_SLIDER_HPP_
