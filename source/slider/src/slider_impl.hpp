// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_SLIDER_IMPL_HPP_
#define VIEW_FERRY_SLIDER_IMPL_HPP_

#include <view_ferry/slider.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <d2d1.h>
#endif

struct view_ferry::Slider::Impl {
    static constexpr int THUMB_RADIUS = 7;
    static int track_inset(int extent) noexcept {
        return extent > 2 * THUMB_RADIUS ? THUMB_RADIUS : extent / 2;
    }
    struct RangeRequest;
    struct StepRequest;
    struct ValueRequest;
    struct OrientationRequest;
    enum class ValueSource { SETTER, INPUT };
    enum class Drag { NONE, STARTING, ACTIVE };

    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    int minimum = 0;
    int maximum = 100;
    unsigned int step_value = 1;
    int current = 0;
    SliderOrientation direction = SliderOrientation::HORIZONTAL;
    Drag drag = Drag::NONE;

    void refresh() noexcept;
    bool cancel_drag() noexcept;
    ErrorCode publish_state() noexcept;
    ErrorCode publish_orientation(SliderOrientation value) noexcept;
    ErrorCode set_range(int lower, int upper) noexcept;
    ErrorCode set_value(long long value, ValueSource source) noexcept;
    ErrorCode set_from_pointer(ControlPosition point) noexcept;
#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
#elif defined(VIEW_FERRY_X11)
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif
};

#endif  // VIEW_FERRY_SLIDER_IMPL_HPP_
