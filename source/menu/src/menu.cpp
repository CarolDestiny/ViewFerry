// SPDX-License-Identifier: Apache-2.0

#include <new>

#include "menu_impl.hpp"
#include "menu_items.hpp"

#ifdef VIEW_FERRY_X11
#include <X11/keysym.h>
#endif

namespace view_ferry {
    constexpr std::size_t Menu::Impl::NO_ITEM;

    namespace {
        bool valid_utf8(const std::string& text) noexcept {
            unsigned remaining = 0;
            unsigned low = 0x80;
            unsigned high = 0xbf;
            for (const unsigned char value : text) {
                if (remaining) {
                    if (value < low || value > high) return false;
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

        bool valid_kind(MenuItemKind kind) noexcept {
            return kind == MenuItemKind::COMMAND ||
                   kind == MenuItemKind::SEPARATOR ||
                   kind == MenuItemKind::SUBMENU;
        }
    }  // namespace

    bool menu_detail::valid_items(const std::vector<MenuItem>& items) noexcept {
        for (std::size_t i = 0; i < items.size(); ++i) {
            const auto& item = items[i];
            if (item.id.empty() || item.id.find('\0') != std::string::npos ||
                !valid_utf8(item.id) || !valid_utf8(item.text) ||
                !valid_kind(item.kind)) {
                return false;
            }
            for (std::size_t j = 0; j < i; ++j) {
                if (items[j].id == item.id) {
                    return false;
                }
            }
            if (item.kind == MenuItemKind::SEPARATOR &&
                (item.enabled || item.checked)) {
                return false;
            }
        }
        return true;
    }

    struct Menu::Impl::ItemsRequest final : control_detail::ExtensionRequest {
        explicit ItemsRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        std::vector<MenuItem> values;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                try { values = state.values; } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                return ErrorCode::SUCCESS;
            }
            if (!menu_detail::valid_items(values)) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            state.owner.on_cancel_interaction();
            state.cursor = NO_ITEM;
            state.values.swap(values);
            state.refresh();
            return state.publish_state();
        }
    };

    struct Menu::Impl::StateRequest final : control_detail::ExtensionRequest {
        enum class Kind { ENABLED, CHECKED };
        StateRequest(Impl& state, Kind kind) noexcept : state(state), kind(kind) {}
        Impl& state;
        Kind kind;
        std::string id;
        bool value = false;

        ErrorCode apply() noexcept override {
            auto* item = state.find(id);
            if (!item || item->kind == MenuItemKind::SEPARATOR) {
                return ErrorCode::INVALID_STATE;
            }
            if (kind == Kind::ENABLED) {
                item->enabled = value;
                if (!value && state.pressed != NO_ITEM &&
                    !state.can_activate(state.pressed)) {
                    state.owner.on_cancel_interaction();
                }
            } else {
                item->checked = value;
            }
            state.refresh();
            return state.publish_state();
        }
    };

    struct Menu::Impl::ActivateRequest final
        : control_detail::ExtensionRequest {
        explicit ActivateRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        MenuAction event;
        bool notify_caller = false;

        ErrorCode apply() noexcept override {
            auto* item = state.find(event.id);
            if (!item || !state.host.enabled || !item->enabled ||
                item->kind == MenuItemKind::SEPARATOR) {
                return ErrorCode::INVALID_STATE;
            }
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            if (state.host.owner) {
                return state.fire(*item, event.source);
            }
#endif
            // The detached path runs under Backend::mutex. Invoke the
            // callback after that lock has been released to permit reentry.
            notify_caller = true;
            return ErrorCode::SUCCESS;
        }
    };

    Menu::Menu() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*this, *host);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            if (impl_) host->native_paint = &Impl::paint;
#endif
        }
    }

    Menu::~Menu() noexcept { delete impl_; }

    ErrorCode Menu::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode Menu::on_observation_attached() noexcept {
        return impl_ ? impl_->publish_state() : ErrorCode::OUT_OF_MEMORY;
    }


    void Menu::on_action(const MenuAction&) noexcept {}

    ErrorCode Menu::set_items(const std::vector<MenuItem>& items) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ItemsRequest request(*impl_);
        request.write = true;
        try { request.values = items; } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Menu::items(std::vector<MenuItem>& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ItemsRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result.swap(request.values);
        return status;
    }

    ErrorCode Menu::set_enabled(const std::string& id, bool enabled) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        if (id.empty()) return ErrorCode::INVALID_ARGUMENT;
        Impl::StateRequest request(*impl_, Impl::StateRequest::Kind::ENABLED);
        try {
            request.id = id;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        request.value = enabled;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Menu::set_checked(const std::string& id, bool checked) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        if (id.empty()) return ErrorCode::INVALID_ARGUMENT;
        Impl::StateRequest request(*impl_, Impl::StateRequest::Kind::CHECKED);
        try {
            request.id = id;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        request.value = checked;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Menu::activate(const std::string& id,
                             MenuActionSource source) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        if (id.empty()) return ErrorCode::INVALID_ARGUMENT;
        if (source != MenuActionSource::MOUSE &&
            source != MenuActionSource::KEYBOARD &&
            source != MenuActionSource::AGENT) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        Impl::ActivateRequest request(*impl_);
        try {
            request.event.id = id;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        request.event.source = source;
        const auto result = control_detail::Backend::run(&impl_->host, request);
        if (result == ErrorCode::SUCCESS && request.notify_caller) {
            on_action(request.event);
        }
        return result;
    }

    ErrorCode Menu::Impl::fire(const MenuItem& item,
                               MenuActionSource source) noexcept {
        if (!host.enabled || !item.enabled ||
            item.kind == MenuItemKind::SEPARATOR) {
            return ErrorCode::INVALID_STATE;
        }
        MenuAction event;
        try {
            event.id = item.id;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        event.source = source;
        const auto action = host.publish_action(event.id.c_str());
        if (action == ErrorCode::SUCCESS) {
            owner.on_action(event);
        }
        return action;
    }

    bool Menu::Impl::can_activate(std::size_t index) const noexcept {
        return index < values.size() && values[index].enabled &&
               values[index].kind != MenuItemKind::SEPARATOR;
    }

#if defined(_WIN32) || defined(VIEW_FERRY_X11)
    std::size_t Menu::Impl::row_at(ControlPosition position) const noexcept {
#ifdef VIEW_FERRY_X11
        if (!host.owner || !host.owner->inside_clip(host, position)) {
            return NO_ITEM;
        }
#endif
        return host.contains(position)
                   ? static_cast<std::size_t>(position.y / row_height())
                   : NO_ITEM;
    }

    void Menu::Impl::move_cursor(bool reverse, bool from_edge) noexcept {
        const auto count = values.size();
        auto index =
            from_edge || cursor >= count ? (reverse ? 0 : count) : cursor;
        for (std::size_t visited = 0; visited < count; ++visited) {
            index = reverse ? (index == 0 ? count - 1 : index - 1)
                            : (index >= count - 1 ? 0 : index + 1);
            if (can_activate(index)) {
                cursor = index;
                refresh();
                return;
            }
        }
    }

    Menu::Impl::Press Menu::Impl::activate_key(unsigned key) noexcept {
#ifdef _WIN32
        return key == VK_SPACE    ? Press::SPACE
               : key == VK_RETURN ? Press::ENTER
                                  : Press::NONE;
#else
        // The core translates X11 Return and keypad Enter to 13.
        return key == XK_space ? Press::SPACE
               : key == 13u    ? Press::ENTER
                               : Press::NONE;
#endif
    }
#endif

    void Menu::on_mouse_down(const MouseEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (event.button != MouseButton::LEFT ||
            impl_->press != Impl::Press::NONE) {
            return;
        }
        const auto index = impl_->row_at(event.position);
        if (!impl_->can_activate(index)) {
            return;
        }
        impl_->press = Impl::Press::POINTER;
        impl_->pressed = index;
        if (!impl_->host.begin_press() ||
            impl_->press != Impl::Press::POINTER) {
            on_cancel_interaction();
            return;
        }
        impl_->cursor = index;
        impl_->refresh();
#else
        (void)event;
#endif
    }

    void Menu::on_mouse_up(const MouseEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (event.button != MouseButton::LEFT ||
            impl_->press != Impl::Press::POINTER) {
            return;
        }
        const auto index = impl_->pressed;
        impl_->press = Impl::Press::NONE;
        impl_->pressed = Impl::NO_ITEM;
        const bool released = impl_->host.release_pointer();
        impl_->refresh();
        if (released && index == impl_->row_at(event.position) &&
            impl_->host.accepts_input() && impl_->can_activate(index)) {
            (void)impl_->fire(impl_->values[index], MenuActionSource::MOUSE);
        }
#else
        (void)event;
#endif
    }

    void Menu::on_mouse_capture_lost() noexcept {
        if (impl_->press == Impl::Press::POINTER) {
            impl_->press = Impl::Press::NONE;
            impl_->pressed = Impl::NO_ITEM;
            impl_->refresh();
        }
    }

    void Menu::on_key_down(const KeyEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (!impl_->focused() || impl_->press != Impl::Press::NONE) {
            return;
        }
#ifdef _WIN32
        constexpr unsigned UP = VK_UP, DOWN = VK_DOWN, HOME = VK_HOME,
                           END = VK_END;
#else
        constexpr unsigned UP = XK_Up, DOWN = XK_Down, HOME = XK_Home,
                           END = XK_End;
#endif
        if (event.key == UP || event.key == DOWN || event.key == HOME ||
            event.key == END) {
            impl_->move_cursor(event.key == UP || event.key == END,
                               event.key == HOME || event.key == END);
            return;
        }
        const auto key = Impl::activate_key(event.key);
        if (!event.repeat && key != Impl::Press::NONE) {
            if (!impl_->can_activate(impl_->cursor)) {
                impl_->move_cursor(false, true);
            }
            if (impl_->can_activate(impl_->cursor)) {
                impl_->pressed = impl_->cursor;
                impl_->press = key;
                impl_->refresh();
            }
        }
#else
        (void)event;
#endif
    }

    void Menu::on_key_up(const KeyEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        const auto key = Impl::activate_key(event.key);
        if (key == Impl::Press::NONE || impl_->press != key) {
            return;
        }
        const auto index = impl_->pressed;
        impl_->press = Impl::Press::NONE;
        impl_->pressed = Impl::NO_ITEM;
        impl_->refresh();
        if (impl_->focused() && impl_->can_activate(index)) {
            (void)impl_->fire(impl_->values[index], MenuActionSource::KEYBOARD);
        }
#else
        (void)event;
#endif
    }

    void Menu::on_cancel_interaction() noexcept {
        impl_->press = Impl::Press::NONE;
        impl_->pressed = Impl::NO_ITEM;
#ifdef _WIN32
        if (impl_->host.window) {
            impl_->host.release_pointer();
        }
#elif defined(VIEW_FERRY_X11)
        (void)impl_->host.release_pointer();
#endif
        impl_->refresh();
    }

    MenuItem* Menu::Impl::find(const std::string& id) noexcept {
        for (auto& item : values) if (item.id == id) return &item;
        return nullptr;
    }

    const MenuItem* Menu::Impl::find(const std::string& id) const noexcept {
        for (const auto& item : values) if (item.id == id) return &item;
        return nullptr;
    }

    ErrorCode Menu::Impl::publish_state() noexcept {
        try {
            return host.publish_property("item_count", std::to_string(values.size()));
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    void Menu::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) InvalidateRect(host.window, nullptr, FALSE);
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }
}  // namespace view_ferry
