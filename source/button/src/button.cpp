// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>

#include "button_impl.hpp"

namespace view_ferry {
    Button::Button() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            using Origin = control_detail::Backend::ClickOrigin;
            host->invoke_click = [](Control& control, Origin origin) noexcept {
                static_cast<Button&>(control).on_click(
                    {origin == Origin::AGENT ? ButtonClickSource::AGENT
                                             : ButtonClickSource::CONTROLLER});
            };
            host->native_paint = &Impl::paint;
#endif
#ifdef _WIN32
            host->animate_on_hover = true;
#endif
        }
    }

    Button::~Button() noexcept { delete impl_; }

    ErrorCode Button::on_measure(int available_width,
                                 ControlSize& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto status = impl_->host.measure_text(
            impl_->label, available_width, 2 * impl_->host.theme.spacing,
            2 * impl_->host.theme.spacing, result);
        if (status == ErrorCode::SUCCESS) {
            result.height = (std::max)(result.height, 32);
        }
        return status;
    }

    ErrorCode Button::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode Button::on_observation_attached() noexcept {
        return impl_ ? impl_->publish_text() : ErrorCode::OUT_OF_MEMORY;
    }

    void Button::on_click(const ButtonClickEvent&) noexcept {}

    void Button::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }
}  // namespace view_ferry
