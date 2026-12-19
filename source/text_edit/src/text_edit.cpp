// SPDX-License-Identifier: Apache-2.0

#include <new>

#include "text_edit_impl.hpp"

namespace view_ferry {
    TextEdit::TextEdit() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::get(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
        }
    }

    TextEdit::~TextEdit() noexcept { delete impl_; }

    ErrorCode TextEdit::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }
}  // namespace view_ferry
