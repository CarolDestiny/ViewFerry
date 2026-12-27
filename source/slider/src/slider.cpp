// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>

#include "slider_impl.hpp"

namespace view_ferry {
    namespace {
        ErrorCode publish_integer(control_detail::Backend& host,
                                  const char* name, long long value) noexcept {
            try {
                return host.publish_property(name, std::to_string(value));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
        template <class Integer>
        ErrorCode update_integer(control_detail::Backend& host,
                                 const char* name, Integer& field,
                                 Integer value) noexcept {
            if (value == field) {
                return ErrorCode::SUCCESS;
            }
            const auto result = publish_integer(host, name, value);
            if (result == ErrorCode::SUCCESS) {
                field = value;
            }
            return result;
        }
    }  // namespace

    struct Slider::Impl::RangeRequest final : control_detail::ExtensionRequest {
        explicit RangeRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        int minimum = 0;
        int maximum = 0;
        bool write = false;
        ErrorCode apply() noexcept override {
            if (!write) {
                minimum = state.minimum;
                maximum = state.maximum;
                return ErrorCode::SUCCESS;
            }
            return state.set_range(minimum, maximum);
        }
    };

    struct Slider::Impl::StepRequest final : control_detail::ExtensionRequest {
        explicit StepRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        unsigned int value = 1;
        bool write = false;
        ErrorCode apply() noexcept override {
            if (!write) {
                value = state.step_value;
                return ErrorCode::SUCCESS;
            }
            if (value == 0) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            return update_integer(state.host, "step", state.step_value, value);
        }
    };

    struct Slider::Impl::ValueRequest final : control_detail::ExtensionRequest {
        explicit ValueRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        int value = 0;
        bool write = false;
        ErrorCode apply() noexcept override {
            if (!write) {
                value = state.current;
                return ErrorCode::SUCCESS;
            }
            return state.set_value(value, ValueSource::SETTER);
        }
    };

    struct Slider::Impl::OrientationRequest final
        : control_detail::ExtensionRequest {
        explicit OrientationRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        SliderOrientation value = SliderOrientation::HORIZONTAL;
        bool write = false;
        ErrorCode apply() noexcept override {
            if (!write) {
                value = state.direction;
                return ErrorCode::SUCCESS;
            }
            if (value != SliderOrientation::HORIZONTAL &&
                value != SliderOrientation::VERTICAL) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            if (value == state.direction) {
                return ErrorCode::SUCCESS;
            }
            const auto result = state.publish_orientation(value);
            if (result == ErrorCode::SUCCESS) {
                state.direction = value;
                state.refresh();
            }
            return result;
        }
    };

    Slider::Slider() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#ifdef _WIN32
            host->native_paint = &Impl::paint;
            host->animate_on_hover = true;
#elif defined(VIEW_FERRY_X11)
            host->native_paint = &Impl::paint;
#endif
        }
    }

    Slider::~Slider() noexcept { delete impl_; }

    ErrorCode Slider::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode Slider::on_observation_attached() noexcept {
        return impl_ ? impl_->publish_state() : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode Slider::set_range(int minimum, int maximum) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::RangeRequest request(*impl_);
        request.minimum = minimum;
        request.maximum = maximum;
        request.write = true;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Slider::range(int& minimum, int& maximum) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::RangeRequest request(*impl_);
        const auto result = control_detail::Backend::run(&impl_->host, request);
        if (result == ErrorCode::SUCCESS) {
            minimum = request.minimum;
            maximum = request.maximum;
        }
        return result;
    }

    ErrorCode Slider::set_step(unsigned int step) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::StepRequest request(*impl_);
        request.value = step;
        request.write = true;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Slider::step(unsigned int& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::StepRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result = request.value;
        return status;
    }

    ErrorCode Slider::set_value(int value) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ValueRequest request(*impl_);
        request.value = value;
        request.write = true;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Slider::value(int& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ValueRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result = request.value;
        return status;
    }

    ErrorCode Slider::set_orientation(SliderOrientation orientation) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::OrientationRequest request(*impl_);
        request.value = orientation;
        request.write = true;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Slider::orientation(SliderOrientation& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::OrientationRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result = request.value;
        return status;
    }

    ErrorCode Slider::Impl::set_range(int lower, int upper) noexcept {
        if (lower >= upper) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const auto old_minimum = minimum;
        const auto old_maximum = maximum;
        const auto old_value = current;
        const int clamped = (std::max)(lower, (std::min)(current, upper));
        // Widen first and narrow after clamping. Each recorded revision keeps
        // the value in range, including when a later publication fails.
        auto status = update_integer(host, "minimum", minimum,
                                     (std::min)(minimum, lower));
        if (status == ErrorCode::SUCCESS) {
            status = update_integer(host, "maximum", maximum,
                                    (std::max)(maximum, upper));
        }
        if (status == ErrorCode::SUCCESS) {
            status = update_integer(host, "value", current, clamped);
        }
        if (status == ErrorCode::SUCCESS) {
            status = update_integer(host, "minimum", minimum, lower);
        }
        if (status == ErrorCode::SUCCESS) {
            status = update_integer(host, "maximum", maximum, upper);
        }
        if (minimum != old_minimum || maximum != old_maximum ||
            current != old_value) {
            refresh();
        }
        return status;
    }

    ErrorCode Slider::Impl::set_value(long long value,
                                      ValueSource source) noexcept {
        const auto clamped = static_cast<int>(
            (std::max<long long>)(minimum,
                                  (std::min<long long>)(value, maximum)));
        if (clamped == current) {
            return ErrorCode::SUCCESS;
        }
        const auto result = update_integer(host, "value", current, clamped);
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        refresh();
        if (source == ValueSource::INPUT) {
            static_cast<Slider&>(host.control).on_value_edited(clamped);
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode Slider::Impl::set_from_pointer(ControlPosition point) noexcept {
        const int extent = direction == SliderOrientation::HORIZONTAL
                               ? host.size.width
                               : host.size.height;
        if (extent <= 0 || maximum <= minimum) {
            return ErrorCode::INVALID_STATE;
        }
        long long coordinate =
            direction == SliderOrientation::HORIZONTAL
                ? point.x
                : static_cast<long long>(host.size.height) - point.y;
        const int inset = track_inset(extent);
        const int travel = extent - 2 * inset;
        if (travel <= 0) {
            return ErrorCode::SUCCESS;
        }
        coordinate =
            (std::max<long long>)(0, (std::min<long long>)(coordinate - inset,
                                                           travel));
        const long long value =
            static_cast<long long>(minimum) +
            ((static_cast<long long>(maximum) - minimum) * coordinate +
             travel / 2) /
                travel;
        return set_value(value, ValueSource::INPUT);
    }

    void Slider::on_mouse_down(const MouseEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        auto& state = *impl_;
        if (event.button != MouseButton::LEFT ||
            state.drag != Impl::Drag::NONE ||
            !state.host.contains(event.position)) {
            return;
        }
        state.drag = Impl::Drag::STARTING;
        // Changing focus or capture can synchronously cancel this press.
        const bool captured = state.host.begin_press();
        if (!state.host.accepts_input() || state.drag != Impl::Drag::STARTING) {
            if (state.drag != Impl::Drag::ACTIVE) {
                (void)state.cancel_drag();
                (void)state.host.release_pointer();
            }
            return;
        }
        state.drag = captured ? Impl::Drag::ACTIVE : Impl::Drag::NONE;
        if (captured) {
            state.refresh();
        }
        (void)state.set_from_pointer(event.position);
#else
        (void)event;
#endif
    }

    void Slider::on_mouse_move(const MouseEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        auto& state = *impl_;
#ifdef _WIN32
        const bool captured = GetCapture() == state.host.window;
#else
        const bool captured = state.host.pointer_pressed;
#endif
        if (state.drag == Impl::Drag::ACTIVE && captured &&
            state.host.accepts_input()) {
            (void)state.set_from_pointer(event.position);
        }
#else
        (void)event;
#endif
    }

    void Slider::on_mouse_up(const MouseEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        auto& state = *impl_;
        if (event.button != MouseButton::LEFT ||
            state.drag == Impl::Drag::NONE) {
            return;
        }
        // Settle the old drag before reporting the edit. The callback can
        // pump messages and start a new press.
        const bool active = state.cancel_drag();
        const bool released = state.host.release_pointer();
        if (active && released && state.drag == Impl::Drag::NONE &&
            state.host.accepts_input()) {
            (void)state.set_from_pointer(event.position);
        }
#else
        (void)event;
#endif
    }

    void Slider::on_mouse_capture_lost() noexcept {
        if (impl_) {
            (void)impl_->cancel_drag();
        }
    }

    void Slider::on_cancel_interaction() noexcept {
        if (impl_) {
            (void)impl_->cancel_drag();
        }
    }

    void Slider::on_key_down(const KeyEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (event.repeat || !impl_->host.accepts_input()) {
            return;
        }
#ifdef _WIN32
        const bool first = event.key == VK_HOME;
        const bool last = event.key == VK_END;
        const bool increase = event.key == VK_RIGHT || event.key == VK_UP;
        const bool decrease = event.key == VK_LEFT || event.key == VK_DOWN;
#else
        const bool first = event.key == XK_Home;
        const bool last = event.key == XK_End;
        const bool increase = event.key == XK_Right || event.key == XK_Up;
        const bool decrease = event.key == XK_Left || event.key == XK_Down;
#endif
        if (first || last) {
            (void)impl_->set_value(first ? impl_->minimum : impl_->maximum,
                                   Impl::ValueSource::INPUT);
            return;
        }
        if (!increase && !decrease) {
            return;
        }
        const long long delta =
            static_cast<long long>(impl_->step_value) * (increase ? 1 : -1);
        (void)impl_->set_value(static_cast<long long>(impl_->current) + delta,
                               Impl::ValueSource::INPUT);
#else
        (void)event;
#endif
    }

    void Slider::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying)
            InvalidateRect(host.window, nullptr, FALSE);
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }

    bool Slider::Impl::cancel_drag() noexcept {
        const bool active = drag == Drag::ACTIVE;
        drag = Drag::NONE;
        if (active) {
            refresh();
        }
        return active;
    }

    ErrorCode Slider::Impl::publish_orientation(
        SliderOrientation value) noexcept {
        try {
            return host.publish_property("orientation",
                                         value == SliderOrientation::HORIZONTAL
                                             ? "horizontal"
                                             : "vertical");
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    ErrorCode Slider::Impl::publish_state() noexcept {
        auto status = publish_integer(host, "minimum", minimum);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        status = publish_integer(host, "maximum", maximum);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        status = publish_integer(host, "value", current);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        status = publish_integer(host, "step", step_value);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        return publish_orientation(direction);
    }
}  // namespace view_ferry
