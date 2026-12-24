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
            state.group.swap(value);
            return state.checked ? state.select_group_member()
                                 : ErrorCode::SUCCESS;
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
        return impl_->checked ? impl_->select_group_member()
                              : impl_->publish_checked();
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
        checked = value;
        refresh();
        return checked ? select_group_member() : publish_checked();
    }

    ErrorCode RadioButton::Impl::select_group_member() noexcept {
        auto result = ErrorCode::SUCCESS;
#ifdef _WIN32
        if (host.window && !group.empty()) {
            for (HWND window = GetWindow(GetParent(host.window), GW_CHILD);
                 window; window = GetWindow(window, GW_HWNDNEXT)) {
                auto* radio = sibling(window);
                if (radio && radio->checked) {
                    const auto changed = radio->set_checked(false);
                    if (result == ErrorCode::SUCCESS) {
                        result = changed;
                    }
                }
            }
        }
#endif
        const auto published = publish_checked();
        return result == ErrorCode::SUCCESS ? published : result;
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
                if (GetFocus() == window && radio->host.accepts_input()) {
                    (void)radio->set_checked(true);
                }
                return;
            }
        }
    }
#endif

    bool RadioButton::Impl::active() const noexcept {
#ifdef _WIN32
        return host.accepts_input() && GetFocus() == host.window;
#else
        return false;
#endif
    }

    RadioButton::Impl::Press RadioButton::Impl::key(unsigned int code) noexcept {
#ifdef _WIN32
        return code == VK_SPACE ? Press::SPACE
                                : code == VK_RETURN ? Press::ENTER : Press::NONE;
#else
        (void)code;
        return Press::NONE;
#endif
    }

    void RadioButton::on_mouse_down(const MouseEvent& event) noexcept {
#ifdef _WIN32
        if (event.button != MouseButton::LEFT || impl_->press != Impl::Press::NONE ||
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
#ifdef _WIN32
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
            (void)impl_->set_checked(true);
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
        if (impl_->active()) {
            (void)impl_->set_checked(true);
        }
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
#endif
    }

    ErrorCode RadioButton::Impl::publish_text() noexcept {
        return host.publish_property("text", label);
    }

    ErrorCode RadioButton::Impl::publish_checked() noexcept {
        return host.publish_property("checked", checked ? "true" : "false");
    }
}  // namespace view_ferry
