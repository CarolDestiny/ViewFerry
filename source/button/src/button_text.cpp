// SPDX-License-Identifier: Apache-2.0

#include "button_impl.hpp"

namespace view_ferry {
    namespace {
        bool valid_utf8(const std::string& text) noexcept {
            unsigned remaining = 0;
            unsigned low = 0x80, high = 0xbf;
            for (unsigned char c : text) {
                if (remaining) {
                    if (c < low || c > high) {
                        return false;
                    }
                    --remaining;
                    low = 0x80;
                    high = 0xbf;
                } else if (c < 0x80) {
                    continue;
                } else if (c < 0xc2 || c > 0xf4) {
                    return false;
                } else {
                    remaining = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
                    // Exclude overlong encodings, surrogates and > U+10FFFF.
                    low = c == 0xe0 ? 0xa0 : c == 0xf0 ? 0x90 : 0x80;
                    high = c == 0xed ? 0x9f : c == 0xf4 ? 0x8f : 0xbf;
                }
            }
            return remaining == 0;
        }
    }  // namespace

    struct Button::Impl::TextRequest final : control_detail::ExtensionRequest {
        explicit TextRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        std::string value;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (write) {
                if (!valid_utf8(value)) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                state.label.swap(value);
                state.refresh();
                state.host.request_layout();
                return state.publish_text();
            } else {
                try {
                    value = state.label;
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
            }
            return ErrorCode::SUCCESS;
        }
    };

    ErrorCode Button::set_text(const std::string& text) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::TextRequest request(*impl_);
        request.write = true;
        try {
            request.value = text;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Button::Impl::publish_text() noexcept {
        return host.publish_property("text", label);
    }

    void Button::Impl::publish_click() noexcept {
        (void)host.publish_action("click");
    }

    ErrorCode Button::text(std::string& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::TextRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result.swap(request.value);
        }
        return status;
    }
}  // namespace view_ferry
