// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>

#include "status_bar_impl.hpp"

namespace view_ferry {
    namespace {
        ErrorCode publish_unsigned(control_detail::Backend& host,
                                   const char* name,
                                   unsigned int value) noexcept {
            try {
                return host.publish_property(name, std::to_string(value));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
    }

    struct StatusBar::Impl::TextRequest final
        : control_detail::ExtensionRequest {
        explicit TextRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        std::string value;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                try {
                    value = state.value;
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                return ErrorCode::SUCCESS;
            }
            state.value.swap(value);
            state.refresh();
            state.host.request_layout();
            return state.publish_state();
        }
    };

    struct StatusBar::Impl::ProgressRequest final
        : control_detail::ExtensionRequest {
        explicit ProgressRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        unsigned int value = 0;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                value = state.progress_value;
                return ErrorCode::SUCCESS;
            }
            state.progress_value = value > 100u ? 100u : value;
            state.progress_visible = true;
            state.refresh();
            return state.publish_state();
        }
    };

    struct StatusBar::Impl::VisibilityRequest final
        : control_detail::ExtensionRequest {
        explicit VisibilityRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        bool value = false;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                value = state.progress_visible;
                return ErrorCode::SUCCESS;
            }
            state.progress_visible = value;
            state.refresh();
            return state.publish_state();
        }
    };

    StatusBar::StatusBar() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            if (impl_) {
                host->native_paint = &Impl::paint;
            }
#endif
        }
    }

    StatusBar::~StatusBar() noexcept { delete impl_; }

    ErrorCode StatusBar::on_measure(int available_width,
                                    ControlSize& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto status =
            impl_->host.measure_text(impl_->value, available_width,
                                     2 * impl_->host.theme.spacing, 8, result);
        if (status == ErrorCode::SUCCESS) {
            result.height = (std::max)(result.height, 24);
        }
        return status;
    }

    ErrorCode StatusBar::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode StatusBar::on_observation_attached() noexcept {
        return impl_ ? impl_->publish_state() : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode StatusBar::set_text(const std::string& text) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::TextRequest request(*impl_);
        request.write = true;
        try { request.value = text; } catch (...) { return ErrorCode::OUT_OF_MEMORY; }
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode StatusBar::text(std::string& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::TextRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result.swap(request.value);
        return status;
    }

    ErrorCode StatusBar::set_progress(unsigned int progress) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ProgressRequest request(*impl_);
        request.write = true;
        request.value = progress;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode StatusBar::progress(unsigned int& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ProgressRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result = request.value;
        return status;
    }

    ErrorCode StatusBar::set_progress_visible(bool visible) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::VisibilityRequest request(*impl_);
        request.write = true;
        request.value = visible;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode StatusBar::is_progress_visible(bool& visible) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::VisibilityRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) visible = request.value;
        return status;
    }

    ErrorCode StatusBar::Impl::publish_state() noexcept {
        const auto text_result = host.publish_property("text", value);
        if (text_result != ErrorCode::SUCCESS) return text_result;
        const auto progress_result =
            publish_unsigned(host, "progress", progress_value);
        if (progress_result != ErrorCode::SUCCESS) return progress_result;
        return host.publish_property("progress_visible",
                                     progress_visible ? "true" : "false");
    }

    void StatusBar::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }
}  // namespace view_ferry
