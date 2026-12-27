// SPDX-License-Identifier: Apache-2.0

#include <new>

#include "toggle_switch_impl.hpp"

namespace view_ferry {
    struct ToggleSwitch::Impl::CheckedRequest final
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

    ToggleSwitch::ToggleSwitch() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#ifdef _WIN32
            host->native_paint = &Impl::paint;
            host->animate_on_hover = true;
#elif defined(VIEW_FERRY_X11)
            host->native_paint = &Impl::paint;
#endif
        }
    }

    ToggleSwitch::~ToggleSwitch() noexcept { delete impl_; }

    ErrorCode ToggleSwitch::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode ToggleSwitch::on_observation_attached() noexcept {
        return impl_ ? impl_->publish_checked(impl_->checked)
                     : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode ToggleSwitch::set_checked(bool checked) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::CheckedRequest request(*impl_);
        request.write = true;
        request.value = checked;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ToggleSwitch::is_checked(bool& checked) const noexcept {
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

    bool ToggleSwitch::Impl::active() const noexcept {
#ifdef _WIN32
        return host.accepts_input() && GetFocus() == host.window;
#elif defined(VIEW_FERRY_X11)
        return host.accepts_input() && host.owner->focused(host);
#else
        return false;
#endif
    }

    ToggleSwitch::Impl::Press ToggleSwitch::Impl::key(
        unsigned int code) noexcept {
#ifdef _WIN32
        return code == VK_SPACE    ? Press::SPACE
               : code == VK_RETURN ? Press::ENTER
                                   : Press::NONE;
#elif defined(VIEW_FERRY_X11)
        // The window dispatcher normalizes Return and keypad Enter to 13.
        return code == XK_space ? Press::SPACE
               : code == 13     ? Press::ENTER
                                : Press::NONE;
#else
        (void)code;
        return Press::NONE;
#endif
    }

    void ToggleSwitch::on_mouse_down(const MouseEvent& event) noexcept {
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

    void ToggleSwitch::on_mouse_up(const MouseEvent& event) noexcept {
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

    void ToggleSwitch::on_mouse_enter() noexcept {
        impl_->hovered = true;
        impl_->refresh();
    }

    void ToggleSwitch::on_mouse_leave() noexcept {
        impl_->hovered = false;
        impl_->refresh();
    }

    void ToggleSwitch::on_mouse_capture_lost() noexcept {
        if (impl_->press == Impl::Press::MOUSE) {
            impl_->press = Impl::Press::NONE;
            impl_->refresh();
        }
    }

    void ToggleSwitch::on_key_down(const KeyEvent& event) noexcept {
        const auto key = Impl::key(event.key);
        if (!event.repeat && key != Impl::Press::NONE && impl_->active() &&
            impl_->press == Impl::Press::NONE) {
            impl_->press = key;
            impl_->refresh();
        }
    }

    void ToggleSwitch::on_key_up(const KeyEvent& event) noexcept {
        const auto key = Impl::key(event.key);
        if (key == Impl::Press::NONE || impl_->press != key) {
            return;
        }
        impl_->press = Impl::Press::NONE;
        impl_->refresh();
        impl_->toggle_from_input();
    }

    void ToggleSwitch::on_cancel_interaction() noexcept {
        impl_->press = Impl::Press::NONE;
        impl_->hovered = false;
        impl_->refresh();
    }

    void ToggleSwitch::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }

    ErrorCode ToggleSwitch::Impl::publish_checked(bool value) noexcept {
        return host.publish_property("checked", value ? "true" : "false");
    }

    ErrorCode ToggleSwitch::Impl::set_checked(bool value) noexcept {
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

    void ToggleSwitch::Impl::toggle_from_input() noexcept {
        const bool value = !checked;
        if (active() && set_checked(value) == ErrorCode::SUCCESS) {
            static_cast<ToggleSwitch&>(host.control).on_toggled(value);
        }
    }
}  // namespace view_ferry
