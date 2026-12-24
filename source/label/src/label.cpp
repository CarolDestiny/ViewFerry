// SPDX-License-Identifier: Apache-2.0

#include <new>

#include "label_impl.hpp"

namespace view_ferry {
    namespace {
        bool valid_utf8(const std::string& text) noexcept {
            unsigned remaining = 0;
            unsigned low = 0x80;
            unsigned high = 0xbf;
            for (const unsigned char value : text) {
                if (remaining) {
                    if (value < low || value > high) {
                        return false;
                    }
                    --remaining;
                    low = 0x80;
                    high = 0xbf;
                } else if (value < 0x80) {
                    continue;
                } else if (value < 0xc2 || value > 0xf4) {
                    return false;
                } else {
                    remaining = value < 0xe0 ? 1 : value < 0xf0 ? 2 : 3;
                    low = value == 0xe0 ? 0xa0 : value == 0xf0 ? 0x90 : 0x80;
                    high = value == 0xed ? 0x9f : value == 0xf4 ? 0x8f : 0xbf;
                }
            }
            return remaining == 0;
        }
    }  // namespace

    struct Label::Impl::TextRequest final : control_detail::ExtensionRequest {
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
            if (!valid_utf8(value)) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            state.value.swap(value);
            state.refresh();
            state.host.request_layout();
            return state.publish_text();
        }
    };

    struct Label::Impl::StyleRequest final : control_detail::ExtensionRequest {
        explicit StyleRequest(Impl& state) noexcept : state(state) {}

        Impl& state;
        LabelStyle value = LabelStyle::BODY;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                value = state.style;
                return ErrorCode::SUCCESS;
            }
            if (value != state.style) {
                state.style = value;
                state.refresh();
                state.host.request_layout();
            }
            return ErrorCode::SUCCESS;
        }
    };

    float Label::Impl::font_size() const noexcept {
        const float base = host.theme.font_size;
        if (style == LabelStyle::TITLE) {
            return base * 1.5f;
        }
        if (style == LabelStyle::HEADING) {
            return base * 1.2f;
        }
        return base;
    }

    Label::Label() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            host->native_paint = &Impl::paint;
#endif
        }
    }

    Label::~Label() noexcept { delete impl_; }

    ErrorCode Label::on_measure(int available_width,
                                ControlSize& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto status = impl_->host.measure_text(
            impl_->value, available_width, 2 * impl_->host.theme.spacing, 4,
            result, impl_->font_size());
        return status;
    }

    ErrorCode Label::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode Label::on_observation_attached() noexcept {
        return impl_ ? impl_->publish_text() : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode Label::set_text(const std::string& text) noexcept {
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

    ErrorCode Label::text(std::string& result) const noexcept {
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

    ErrorCode Label::set_style(LabelStyle style) noexcept {
        if (style != LabelStyle::BODY && style != LabelStyle::TITLE &&
            style != LabelStyle::HEADING && style != LabelStyle::MUTED) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::StyleRequest request(*impl_);
        request.write = true;
        request.value = style;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Label::style(LabelStyle& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::StyleRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.value;
        }
        return status;
    }

    void Label::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }

    ErrorCode Label::Impl::publish_text() noexcept {
        return host.publish_property("text", value);
    }
}  // namespace view_ferry
