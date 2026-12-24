// SPDX-License-Identifier: Apache-2.0

#include <new>

#include "progress_bar_impl.hpp"

namespace view_ferry {
    namespace {
        ErrorCode publish_unsigned(control_detail::Backend& backend,
                                   const char* name,
                                   unsigned int value) noexcept {
            try {
                return backend.publish_property(name, std::to_string(value));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
    }  // namespace

    struct ProgressBar::Impl::RangeRequest final
        : control_detail::ExtensionRequest {
        explicit RangeRequest(Impl& state) noexcept : state(state) {}

        Impl& state;
        unsigned int minimum = 0;
        unsigned int maximum = 0;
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
            if (state.current < minimum) {
                state.current = minimum;
            }
            if (state.current > maximum) {
                state.current = maximum;
            }
            state.refresh();
            const auto range_result = state.publish_range();
            return range_result == ErrorCode::SUCCESS
                       ? state.publish_value()
                       : range_result;
        }
    };

    struct ProgressBar::Impl::ValueRequest final
        : control_detail::ExtensionRequest {
        explicit ValueRequest(Impl& state) noexcept : state(state) {}

        Impl& state;
        unsigned int value = 0;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (write) {
                if (value < state.minimum) {
                    value = state.minimum;
                }
                if (value > state.maximum) {
                    value = state.maximum;
                }
                state.current = value;
                state.refresh();
                return state.publish_value();
            }
            value = state.current;
            return ErrorCode::SUCCESS;
        }
    };

    ProgressBar::ProgressBar() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            host->native_paint = &Impl::paint;
#endif
        }
    }

    ProgressBar::~ProgressBar() noexcept { delete impl_; }

    ErrorCode ProgressBar::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode ProgressBar::on_observation_attached() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto range_result = impl_->publish_range();
        return range_result == ErrorCode::SUCCESS ? impl_->publish_value()
                                                   : range_result;
    }

    ErrorCode ProgressBar::set_range(unsigned int minimum,
                                     unsigned int maximum) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::RangeRequest request(*impl_);
        request.minimum = minimum;
        request.maximum = maximum;
        request.write = true;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ProgressBar::range(unsigned int& minimum,
                                 unsigned int& maximum) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::RangeRequest request(*impl_);
        const auto result = control_detail::Backend::run(&impl_->host, request);
        if (result == ErrorCode::SUCCESS) {
            minimum = request.minimum;
            maximum = request.maximum;
        }
        return result;
    }

    ErrorCode ProgressBar::set_value(unsigned int value) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ValueRequest request(*impl_);
        request.value = value;
        request.write = true;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ProgressBar::value(unsigned int& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ValueRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.value;
        }
        return status;
    }

    ErrorCode ProgressBar::Impl::publish_range() noexcept {
        const auto minimum_result =
            publish_unsigned(host, "minimum", minimum);
        return minimum_result == ErrorCode::SUCCESS
                   ? publish_unsigned(host, "maximum", maximum)
                   : minimum_result;
    }

    ErrorCode ProgressBar::Impl::publish_value() noexcept {
        return publish_unsigned(host, "value", current);
    }

    void ProgressBar::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }
}  // namespace view_ferry
