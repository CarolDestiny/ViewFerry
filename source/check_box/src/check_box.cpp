// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>

#include "check_box_impl.hpp"
#include "control_keys.hpp"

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

    struct CheckBox::Impl::TextRequest final
        : control_detail::ExtensionRequest {
        explicit TextRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        std::string value;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                try {
                    value = state.label;
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                return ErrorCode::SUCCESS;
            }
            if (!valid_utf8(value)) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            state.label.swap(value);
            state.refresh();
            state.host.request_layout();
            return state.publish_text();
        }
    };

    struct CheckBox::Impl::CheckedRequest final
        : control_detail::ExtensionRequest {
        explicit CheckedRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        bool value = false;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (write) {
                return state.set_checked(value);
            }
            value = state.checked;
            return ErrorCode::SUCCESS;
        }
    };

    CheckBox::CheckBox() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            host->native_paint = &Impl::paint;
#endif
#ifdef _WIN32
            host->animate_on_hover = true;
#endif
        }
    }

    CheckBox::~CheckBox() noexcept { delete impl_; }

    ErrorCode CheckBox::on_measure(int available_width,
                                   ControlSize& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto status =
            impl_->host.measure_text(impl_->label, available_width,
                                     20 + impl_->host.theme.spacing, 4, result);
        if (status == ErrorCode::SUCCESS) {
            result.height = (std::max)(result.height, 22);
        }
        return status;
    }

    ErrorCode CheckBox::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode CheckBox::on_observation_attached() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto text_result = impl_->publish_text();
        return text_result == ErrorCode::SUCCESS
                   ? impl_->publish_checked(impl_->checked)
                   : text_result;
    }

    ErrorCode CheckBox::set_text(const std::string& text) noexcept {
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

    ErrorCode CheckBox::text(std::string& result) const noexcept {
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

    ErrorCode CheckBox::set_checked(bool checked) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::CheckedRequest request(*impl_);
        request.write = true;
        request.value = checked;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode CheckBox::is_checked(bool& checked) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::CheckedRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            checked = request.value;
        }
        return status;
    }

    bool CheckBox::Impl::active() const noexcept {
#ifdef _WIN32
        return host.accepts_input() && GetFocus() == host.window;
#elif defined(VIEW_FERRY_X11)
        return host.accepts_input() && host.owner->focused(host);
#else
        return false;
#endif
    }

    CheckBox::Impl::Press CheckBox::Impl::key(unsigned int code) noexcept {
#ifdef _WIN32
        return code == VK_SPACE    ? Press::SPACE
               : code == VK_RETURN ? Press::ENTER
                                   : Press::NONE;
#elif defined(VIEW_FERRY_X11)
        return code == 32   ? Press::SPACE
               : code == 13 ? Press::ENTER
                            : Press::NONE;
#else
        (void)code;
        return Press::NONE;
#endif
    }

    void CheckBox::on_mouse_down(const MouseEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (event.button != MouseButton::LEFT ||
            impl_->press != Impl::Press::NONE ||
            !impl_->host.contains(event.position)) {
            return;
        }
        impl_->press = Impl::Press::MOUSE;
        if (!impl_->host.begin_press() || !impl_->active() ||
            impl_->press != Impl::Press::MOUSE) {
            impl_->press = Impl::Press::NONE;
            impl_->host.release_pointer();
            return;
        }
        impl_->host.track_pointer(event.position);
        impl_->refresh();
#else
        (void)event;
#endif
    }

    void CheckBox::on_mouse_up(const MouseEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (event.button != MouseButton::LEFT ||
            impl_->press != Impl::Press::MOUSE) {
            return;
        }
        impl_->press = Impl::Press::NONE;
        const bool inside = impl_->host.contains(event.position);
        const bool released = impl_->host.release_pointer();
        impl_->host.track_pointer(event.position);
        impl_->refresh();
        if (released && inside) {
            impl_->toggle_from_input();
        }
#else
        (void)event;
#endif
    }

    void CheckBox::on_mouse_enter() noexcept {
        impl_->hovered = true;
        impl_->refresh();
    }

    void CheckBox::on_mouse_leave() noexcept {
        impl_->hovered = false;
        impl_->refresh();
    }

    void CheckBox::on_mouse_capture_lost() noexcept {
        if (impl_->press == Impl::Press::MOUSE) {
            impl_->press = Impl::Press::NONE;
            impl_->refresh();
        }
    }

    void CheckBox::on_key_down(const KeyEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (control_detail::cancel_key(event) && impl_->active()) {
            if (impl_->press != Impl::Press::NONE) {
                const bool mouse = impl_->press == Impl::Press::MOUSE;
                impl_->press = Impl::Press::NONE;
                if (mouse) {
                    (void)impl_->host.release_pointer();
                }
                impl_->refresh();
            }
            on_cancel();
            return;
        }
#endif
        const auto key = Impl::key(event.key);
        if (!event.repeat && key != Impl::Press::NONE && impl_->active() &&
            impl_->press == Impl::Press::NONE) {
            impl_->press = key;
            impl_->refresh();
        }
    }

    void CheckBox::on_key_up(const KeyEvent& event) noexcept {
        const auto key = Impl::key(event.key);
        if (key == Impl::Press::NONE || impl_->press != key) {
            return;
        }
        impl_->press = Impl::Press::NONE;
        impl_->refresh();
        impl_->toggle_from_input();
    }

    void CheckBox::on_cancel_interaction() noexcept {
        impl_->press = Impl::Press::NONE;
        impl_->hovered = false;
        impl_->refresh();
    }

    void CheckBox::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }

    ErrorCode CheckBox::Impl::publish_text() noexcept {
        return host.publish_property("text", label);
    }

    ErrorCode CheckBox::Impl::publish_checked(bool value) noexcept {
        return host.publish_property("checked", value ? "true" : "false");
    }

    ErrorCode CheckBox::Impl::set_checked(bool value) noexcept {
        if (checked == value) {
            return ErrorCode::SUCCESS;
        }
        const auto result = publish_checked(value);
        if (result == ErrorCode::SUCCESS) {
            checked = value;
            refresh();
        }
        return result;
    }

    void CheckBox::Impl::toggle_from_input() noexcept {
        const bool value = !checked;
        if (active() && set_checked(value) == ErrorCode::SUCCESS) {
            static_cast<CheckBox&>(host.control).on_toggled(value);
        }
    }
}  // namespace view_ferry
