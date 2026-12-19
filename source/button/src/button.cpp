// SPDX-License-Identifier: Apache-2.0

#include <new>

#include "button_impl.hpp"

namespace view_ferry {
    Button::Button() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::get(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#ifdef _WIN32
            host->native_paint = &Impl::paint;
#endif
        }
    }

    Button::~Button() noexcept { delete impl_; }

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
#endif
    }
}  // namespace view_ferry
