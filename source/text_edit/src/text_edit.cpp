// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>

#include "text_edit_impl.hpp"

namespace view_ferry {
    TextEdit::TextEdit() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            if (impl_) {
                host->native_paint = &Impl::paint;
#ifdef _WIN32
                host->animate_on_hover = true;
#endif
            }
#endif
        }
    }

    TextEdit::~TextEdit() noexcept { delete impl_; }

    ErrorCode TextEdit::on_measure(int available_width,
                                   ControlSize& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto status = impl_->host.measure_text(
            {}, available_width, 2 * impl_->host.theme.spacing,
            2 * impl_->host.theme.spacing, result);
        if (status == ErrorCode::SUCCESS) {
            result.height = (std::max)(result.height, 30);
            result.width = (std::min)(available_width, 160);
        }
        return status;
    }

    ErrorCode TextEdit::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode TextEdit::on_observation_attached() noexcept {
        return impl_ ? impl_->publish_text() : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode TextEdit::Impl::publish_text() noexcept {
        return publish_text(value);
    }

    ErrorCode TextEdit::Impl::publish_text(
        const std::string& committed) noexcept {
        return host.publish_property("text", committed);
    }

    void TextEdit::Impl::notify_text_edited(
        const EditNotification& notification) noexcept {
        if (notification.ready) {
            static_cast<TextEdit&>(host.control)
                .on_text_edited(notification.text);
        }
    }

    void TextEdit::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }
}  // namespace view_ferry
