// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>

#include "radio_button_impl.hpp"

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

    struct RadioButton::Impl::TextRequest final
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

    struct RadioButton::Impl::CheckedRequest final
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

    struct RadioButton::Impl::GroupRequest final
        : control_detail::ExtensionRequest {
        explicit GroupRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        std::string value;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                try {
                    value = state.group;
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                return ErrorCode::SUCCESS;
            }
            if (!valid_utf8(value)) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            if (state.group == value) {
                return ErrorCode::SUCCESS;
            }
            state.group.swap(value);
            const auto result = state.checked ? state.clear_group_members()
                                              : ErrorCode::SUCCESS;
            if (result != ErrorCode::SUCCESS) {
                state.group.swap(value);
            }
            return result;
        }
    };

    RadioButton::RadioButton() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#ifdef _WIN32
            if (impl_) {
                host->native_paint = &Impl::paint;
                host->animate_on_hover = true;
            }
#elif defined(VIEW_FERRY_X11)
            if (impl_) {
                host->native_paint = &Impl::paint;
            }
#endif
        }
    }

    RadioButton::~RadioButton() noexcept { delete impl_; }

    ErrorCode RadioButton::on_measure(int available_width,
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

    ErrorCode RadioButton::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode RadioButton::on_observation_attached() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto text_result = impl_->publish_text();
        if (text_result != ErrorCode::SUCCESS) {
            return text_result;
        }
        if (impl_->checked) {
            const auto result = impl_->clear_group_members();
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
        }
        return impl_->publish_checked(impl_->checked);
    }

    ErrorCode RadioButton::set_text(const std::string& text) noexcept {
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

    ErrorCode RadioButton::text(std::string& result) const noexcept {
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

    ErrorCode RadioButton::set_checked(bool checked) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::CheckedRequest request(*impl_);
        request.write = true;
        request.value = checked;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode RadioButton::is_checked(bool& checked) const noexcept {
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

    ErrorCode RadioButton::set_group(const std::string& group) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::GroupRequest request(*impl_);
        request.write = true;
        try {
            request.value = group;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode RadioButton::group(std::string& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::GroupRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result.swap(request.value);
        }
        return status;
    }

    ErrorCode RadioButton::Impl::set_checked(bool value) noexcept {
        if (checked == value) {
            return ErrorCode::SUCCESS;
        }
        if (value) {
            const auto result = clear_group_members();
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
        }
        const auto result = publish_checked(value);
        if (result == ErrorCode::SUCCESS) {
            checked = value;
            refresh();
        }
        return result;
    }

    ErrorCode RadioButton::Impl::clear_group_members() noexcept {
#ifdef _WIN32
        if (host.window && !group.empty()) {
            for (HWND window = GetWindow(GetParent(host.window), GW_CHILD);
                 window; window = GetWindow(window, GW_HWNDNEXT)) {
                auto* radio = sibling(window);
                if (radio && radio->checked) {
                    const auto changed = radio->set_checked(false);
                    if (changed != ErrorCode::SUCCESS) {
                        return changed;
                    }
                }
            }
        }
#elif defined(VIEW_FERRY_X11)
        if (host.owner && !group.empty()) {
            auto& owner = *host.owner;
            for (auto* candidate = owner.adjacent_sibling(host, false);
                 candidate && candidate != &host;
                 candidate = owner.adjacent_sibling(*candidate, false)) {
                auto* radio = sibling(*candidate);
                if (radio && radio->checked) {
                    const auto changed = radio->set_checked(false);
                    if (changed != ErrorCode::SUCCESS) {
                        return changed;
                    }
                }
            }
        }
#endif
        return ErrorCode::SUCCESS;
    }

    void RadioButton::Impl::select_from_input() noexcept {
        if (!checked && active() && set_checked(true) == ErrorCode::SUCCESS) {
            static_cast<RadioButton&>(host.control).on_selected();
        }
    }

#ifdef _WIN32
    RadioButton::Impl* RadioButton::Impl::sibling(HWND window) noexcept {
        if (window == host.window ||
            GetWindowLongPtrW(window, GWLP_WNDPROC) !=
                reinterpret_cast<LONG_PTR>(
                    &control_detail::Backend::window_proc)) {
            return nullptr;
        }
        const auto* backend = reinterpret_cast<control_detail::Backend*>(
            GetWindowLongPtrW(window, GWLP_USERDATA));
        if (!backend || backend->owner != host.owner || !backend->ready ||
            backend->destroying) {
            return nullptr;
        }
        auto* radio = dynamic_cast<RadioButton*>(&backend->control);
        return radio && radio->impl_->group == group ? radio->impl_ : nullptr;
    }

    void RadioButton::Impl::select_adjacent(bool reverse) noexcept {
        if (group.empty() || !active()) {
            return;
        }
        auto window = host.window;
        while (true) {
            const auto next =
                GetWindow(window, reverse ? GW_HWNDPREV : GW_HWNDNEXT);
            window = next ? next
                          : GetWindow(host.window,
                                      reverse ? GW_HWNDLAST : GW_HWNDFIRST);
            if (!window || window == host.window) {
                return;
            }
            auto* radio = sibling(window);
            if (radio && radio->host.accepts_input()) {
                SetFocus(window);
                // Focus callbacks can change the eligibility or group.
                if (auto* focused = sibling(window)) {
                    focused->select_from_input();
                }
                return;
            }
        }
    }
#elif defined(VIEW_FERRY_X11)
    RadioButton::Impl* RadioButton::Impl::sibling(
        control_detail::Backend& candidate) noexcept {
        if (&candidate == &host || candidate.owner != host.owner ||
            candidate.parent != host.parent || !candidate.ready ||
            candidate.destroying) {
            return nullptr;
        }
        auto* radio = dynamic_cast<RadioButton*>(&candidate.control);
        return radio && radio->impl_ && radio->impl_->group == group
                   ? radio->impl_
                   : nullptr;
    }

    void RadioButton::Impl::select_adjacent(bool reverse) noexcept {
        if (group.empty() || !active()) {
            return;
        }
        auto* owner = host.owner;
        for (auto* candidate = owner->adjacent_sibling(host, reverse);
             candidate && candidate != &host;
             candidate = owner->adjacent_sibling(*candidate, reverse)) {
            if (!sibling(*candidate) || !candidate->accepts_input()) {
                continue;
            }
            if (owner->focus(candidate) != ErrorCode::SUCCESS ||
                host.owner != owner || group.empty()) {
                return;
            }
            // Focus hooks can mutate the group or detach its members. Find the
            // new focus again in the attached siblings before using it.
            for (auto* current = owner->adjacent_sibling(host, reverse);
                 current && current != &host;
                 current = owner->adjacent_sibling(*current, reverse)) {
                if (current == candidate) {
                    if (auto* radio = sibling(*current)) {
                        radio->select_from_input();
                    }
                    return;
                }
            }
            return;
        }
    }
#endif

    bool RadioButton::Impl::active() const noexcept {
#ifdef _WIN32
        return host.accepts_input() && GetFocus() == host.window;
#elif defined(VIEW_FERRY_X11)
        return host.accepts_input() && host.owner->focused(host);
#else
        return false;
#endif
    }

    RadioButton::Impl::Press RadioButton::Impl::key(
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

    void RadioButton::on_mouse_down(const MouseEvent& event) noexcept {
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

    void RadioButton::on_mouse_up(const MouseEvent& event) noexcept {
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
            impl_->select_from_input();
        }
#else
        (void)event;
#endif
    }

    void RadioButton::on_mouse_enter() noexcept {
        impl_->hovered = true;
        impl_->refresh();
    }

    void RadioButton::on_mouse_leave() noexcept {
        impl_->hovered = false;
        impl_->refresh();
    }

    void RadioButton::on_mouse_capture_lost() noexcept {
        if (impl_->press == Impl::Press::MOUSE) {
            impl_->press = Impl::Press::NONE;
            impl_->refresh();
        }
    }

    void RadioButton::on_key_down(const KeyEvent& event) noexcept {
#ifdef _WIN32
        if (event.key == VK_LEFT || event.key == VK_UP ||
            event.key == VK_RIGHT || event.key == VK_DOWN) {
            impl_->select_adjacent(event.key == VK_LEFT || event.key == VK_UP);
            return;
        }
#elif defined(VIEW_FERRY_X11)
        if (event.key == XK_Left || event.key == XK_Up ||
            event.key == XK_Right || event.key == XK_Down) {
            impl_->select_adjacent(event.key == XK_Left || event.key == XK_Up);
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

    void RadioButton::on_key_up(const KeyEvent& event) noexcept {
        const auto key = Impl::key(event.key);
        if (key == Impl::Press::NONE || impl_->press != key) {
            return;
        }
        impl_->press = Impl::Press::NONE;
        impl_->refresh();
        impl_->select_from_input();
    }

    void RadioButton::on_cancel_interaction() noexcept {
        impl_->press = Impl::Press::NONE;
        impl_->hovered = false;
        impl_->refresh();
    }

    void RadioButton::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }

    ErrorCode RadioButton::Impl::publish_text() noexcept {
        return host.publish_property("text", label);
    }

    ErrorCode RadioButton::Impl::publish_checked(bool value) noexcept {
        return host.publish_property("checked", value ? "true" : "false");
    }
}  // namespace view_ferry
