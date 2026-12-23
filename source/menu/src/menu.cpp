// SPDX-License-Identifier: Apache-2.0

#include <new>

#include "menu_impl.hpp"

namespace view_ferry {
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
            for (std::size_t i = 0; i < values.size(); ++i) {
                const auto& item = values[i];
                if (item.id.empty() || !valid_utf8(item.id) ||
                    !valid_utf8(item.text) || !valid_kind(item.kind)) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                for (std::size_t j = 0; j < i; ++j) {
                    if (values[j].id == item.id) return ErrorCode::INVALID_ARGUMENT;
                }
                if (item.kind == MenuItemKind::SEPARATOR &&
                    (item.enabled || item.checked)) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
            }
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
            if (kind == Kind::ENABLED) item->enabled = value;
            else item->checked = value;
            state.refresh();
            return state.publish_state();
        }
    };

    struct Menu::Impl::ActivateRequest final
        : control_detail::ExtensionRequest {
        explicit ActivateRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        std::string id;
        MenuActionSource source = MenuActionSource::KEYBOARD;

        ErrorCode apply() noexcept override {
            auto* item = state.find(id);
            if (!item || item->kind == MenuItemKind::SEPARATOR || !item->enabled) {
                return ErrorCode::INVALID_STATE;
            }
            const auto action = state.host.publish_action(item->id.c_str());
            if (action != ErrorCode::SUCCESS) return action;
            MenuAction event;
            event.id = item->id;
            event.source = source;
            state.owner.on_action(event);
            return ErrorCode::SUCCESS;
        }
    };

    Menu::Menu() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::get(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*this, *host);
#ifdef _WIN32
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
        if (!impl_ || id.empty()) return ErrorCode::INVALID_ARGUMENT;
        Impl::StateRequest request(*impl_, Impl::StateRequest::Kind::ENABLED);
        request.id = id;
        request.value = enabled;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Menu::set_checked(const std::string& id, bool checked) noexcept {
        if (!impl_ || id.empty()) return ErrorCode::INVALID_ARGUMENT;
        Impl::StateRequest request(*impl_, Impl::StateRequest::Kind::CHECKED);
        request.id = id;
        request.value = checked;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Menu::activate(const std::string& id,
                             MenuActionSource source) noexcept {
        if (!impl_ || id.empty()) return ErrorCode::INVALID_ARGUMENT;
        if (source != MenuActionSource::MOUSE &&
            source != MenuActionSource::KEYBOARD &&
            source != MenuActionSource::AGENT) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        Impl::ActivateRequest request(*impl_);
        request.id = id;
        request.source = source;
        return control_detail::Backend::run(&impl_->host, request);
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
#endif
    }
}  // namespace view_ferry
