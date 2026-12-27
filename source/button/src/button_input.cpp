// SPDX-License-Identifier: Apache-2.0

#include "button_impl.hpp"
#include "control_keys.hpp"

namespace view_ferry {
    bool Button::Impl::active() const noexcept {
#ifdef _WIN32
        return host.accepts_input() && GetFocus() == host.window;
#elif defined(VIEW_FERRY_X11)
        return host.accepts_input() && host.owner->focused(host);
#else
        return false;
#endif
    }

    Button::Impl::Press Button::Impl::key(unsigned int code) noexcept {
#ifdef _WIN32
        constexpr unsigned int SPACE = VK_SPACE;
        constexpr unsigned int ENTER = VK_RETURN;
#else
        constexpr unsigned int SPACE = 32;
        constexpr unsigned int ENTER = 13;
#endif
        if (code == SPACE) {
            return Press::SPACE;
        }
        if (code == ENTER) {
            return Press::ENTER;
        }
        return Press::NONE;
    }

    void Button::on_mouse_down(const MouseEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (event.button != MouseButton::LEFT ||
            impl_->press != Impl::Press::NONE ||
            !impl_->host.contains(event.position)) {
            return;
        }
        // Changing focus or pointer capture can synchronously cancel a press.
        impl_->press = Impl::Press::MOUSE;
        if (!impl_->host.begin_press() || !impl_->active() ||
            impl_->press != Impl::Press::MOUSE) {
            impl_->press = Impl::Press::NONE;
            impl_->host.release_pointer();
            return;
        }
        impl_->host.track_pointer(event.position);
        impl_->refresh();
#endif
    }

    void Button::on_mouse_up(const MouseEvent& event) noexcept {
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
        if (released && inside && impl_->active()) {
            impl_->publish_click();
            on_click({ButtonClickSource::MOUSE});
        }
#endif
    }

    void Button::on_mouse_enter() noexcept {
        impl_->hovered = true;
        impl_->refresh();
    }

    void Button::on_mouse_leave() noexcept {
        impl_->hovered = false;
        impl_->refresh();
    }

    void Button::on_mouse_capture_lost() noexcept {
        if (impl_->press == Impl::Press::MOUSE) {
            impl_->press = Impl::Press::NONE;
            impl_->refresh();
        }
    }

    void Button::on_key_down(const KeyEvent& event) noexcept {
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

    void Button::on_key_up(const KeyEvent& event) noexcept {
        const auto key = Impl::key(event.key);
        if (key == Impl::Press::NONE || impl_->press != key) {
            return;
        }
        impl_->press = Impl::Press::NONE;
        impl_->refresh();
        if (impl_->active()) {
            impl_->publish_click();
            on_click({ButtonClickSource::KEYBOARD});
        }
    }

    void Button::on_cancel_interaction() noexcept {
        impl_->press = Impl::Press::NONE;
        impl_->hovered = false;
        impl_->refresh();
    }
}  // namespace view_ferry
