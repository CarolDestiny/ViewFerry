// SPDX-License-Identifier: Apache-2.0

#include <new>

#include "text_edit_impl.hpp"

namespace view_ferry {
    TextEdit::TextEdit() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::get(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#ifdef _WIN32
            if (impl_) {
                host->native_paint = &Impl::paint;
            }
#endif
        }
    }

    TextEdit::~TextEdit() noexcept { delete impl_; }

    ErrorCode TextEdit::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode TextEdit::on_observation_attached() noexcept {
        return impl_ ? impl_->publish_text() : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode TextEdit::Impl::publish_text() noexcept {
        return host.publish_property("text", value);
    }

    void TextEdit::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#endif
    }
}  // namespace view_ferry
