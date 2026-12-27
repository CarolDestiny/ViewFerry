// SPDX-License-Identifier: Apache-2.0

#include <new>

#include "separator_impl.hpp"

namespace view_ferry {
    struct Separator::Impl::OrientationRequest final
        : control_detail::ExtensionRequest {
        explicit OrientationRequest(Impl& state) noexcept : state(state) {}

        Impl& state;
        SeparatorOrientation value = SeparatorOrientation::HORIZONTAL;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (write) {
                state.value = value;
                state.refresh();
                return state.publish_orientation();
            }
            value = state.value;
            return ErrorCode::SUCCESS;
        }
    };

    Separator::Separator() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            host->native_paint = &Impl::paint;
#endif
        }
    }

    Separator::~Separator() noexcept { delete impl_; }

    ErrorCode Separator::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode Separator::on_observation_attached() noexcept {
        return impl_ ? impl_->publish_orientation() : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode Separator::set_orientation(
        SeparatorOrientation orientation) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (orientation != SeparatorOrientation::HORIZONTAL &&
            orientation != SeparatorOrientation::VERTICAL) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        Impl::OrientationRequest request(*impl_);
        request.write = true;
        request.value = orientation;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Separator::orientation(SeparatorOrientation& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::OrientationRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.value;
        }
        return status;
    }

    void Separator::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }

    ErrorCode Separator::Impl::publish_orientation() noexcept {
        return host.publish_property(
            "orientation", value == SeparatorOrientation::HORIZONTAL
                               ? "horizontal"
                               : "vertical");
    }
}  // namespace view_ferry
