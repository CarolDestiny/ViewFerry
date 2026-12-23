// SPDX-License-Identifier: Apache-2.0

#include <limits>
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
    }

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
            if (minimum >= maximum) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            state.minimum = minimum;
            state.maximum = maximum;
            if (state.current < minimum) state.current = minimum;
            if (state.current > maximum) state.current = maximum;
            state.refresh();
            return state.publish_state();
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
            if (value == 0) return ErrorCode::INVALID_ARGUMENT;
            state.step_value = value;
            return state.publish_state();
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
            if (value < state.minimum) value = state.minimum;
            if (value > state.maximum) value = state.maximum;
            state.current = value;
            state.refresh();
            return state.publish_state();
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
            state.direction = value;
            state.refresh();
            return state.publish_state();
        }
    };

    Slider::Slider() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::get(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#ifdef _WIN32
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

    ErrorCode Slider::Impl::move_by(long long delta) noexcept {
        long long candidate = static_cast<long long>(current) + delta;
        if (candidate < minimum) candidate = minimum;
        if (candidate > maximum) candidate = maximum;
        current = static_cast<int>(candidate);
        refresh();
        return publish_state();
    }

    void Slider::on_mouse_down(const MouseEvent& event) noexcept {
#ifdef _WIN32
        if (event.button != MouseButton::LEFT ||
            !impl_->host.contains(event.position))
            return;
        const int extent = impl_->direction == SliderOrientation::HORIZONTAL
                               ? impl_->host.size.width
                               : impl_->host.size.height;
        const int coordinate = impl_->direction == SliderOrientation::HORIZONTAL
                                   ? event.position.x
                                   : impl_->host.size.height - event.position.y;
        if (extent <= 0) return;
        const long long minimum = impl_->minimum;
        const long long maximum = impl_->maximum;
        const long long value = minimum +
            ((maximum - minimum) * coordinate) / extent;
        Impl::ValueRequest request(*impl_);
        request.value = static_cast<int>(value);
        request.write = true;
        (void)request.apply();
#else
        (void)event;
#endif
    }

    void Slider::on_key_down(const KeyEvent& event) noexcept {
#ifdef _WIN32
        if (event.repeat) return;
        const bool increase = event.key == VK_RIGHT || event.key == VK_UP;
        const bool decrease = event.key == VK_LEFT || event.key == VK_DOWN;
        if (!increase && !decrease) return;
        const long long delta = static_cast<long long>(impl_->step_value) *
                                (increase ? 1 : -1);
        (void)impl_->move_by(delta);
#else
        (void)event;
#endif
    }

    void Slider::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) InvalidateRect(host.window, nullptr, FALSE);
#endif
    }

    ErrorCode Slider::Impl::publish_state() noexcept {
        const auto a = publish_integer(host, "minimum", minimum);
        if (a != ErrorCode::SUCCESS) return a;
        const auto b = publish_integer(host, "maximum", maximum);
        if (b != ErrorCode::SUCCESS) return b;
        const auto c = publish_integer(host, "value", current);
        if (c != ErrorCode::SUCCESS) return c;
        const auto d = publish_integer(host, "step", step_value);
        if (d != ErrorCode::SUCCESS) return d;
        return host.publish_property(
            "orientation", direction == SliderOrientation::HORIZONTAL
                               ? "horizontal" : "vertical");
    }
}
