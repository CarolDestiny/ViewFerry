// SPDX-License-Identifier: Apache-2.0

#include <new>

#ifdef _WIN32
#include <windows.h>

#include <climits>
#include <string>
#include <vector>
#endif

#include "combo_box_impl.hpp"

namespace view_ferry {
    constexpr std::size_t ComboBox::NO_SELECTION;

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

        ErrorCode publish_unsigned(control_detail::Backend& host,
                                   const char* name,
                                   std::size_t value) noexcept {
            try {
                return host.publish_property(name, std::to_string(value));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

#ifdef _WIN32
        bool utf8_to_wide(const std::string& value,
                          std::wstring& result) noexcept {
            if (value.empty()) {
                result.clear();
                return true;
            }
            if (value.size() > static_cast<std::size_t>(INT_MAX)) {
                return false;
            }
            const auto length = static_cast<int>(value.size());
            const int required =
                MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                                    length, nullptr, 0);
            if (required <= 0) {
                return false;
            }
            try {
                result.resize(static_cast<std::size_t>(required));
            } catch (...) {
                return false;
            }
            return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                       value.data(), length, &result[0],
                                       required) == required;
        }
#endif
    }  // namespace

    struct ComboBox::Impl::ItemsRequest final
        : control_detail::ExtensionRequest {
        explicit ItemsRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        std::vector<std::string> values;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                try {
                    values = state.values;
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                return ErrorCode::SUCCESS;
            }
            for (const auto& value : values) {
                if (!valid_utf8(value)) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
            }
            state.values.swap(values);
            if (state.index != ComboBox::NO_SELECTION &&
                state.index >= state.values.size()) {
                state.index = state.values.empty() ? ComboBox::NO_SELECTION
                                                   : state.values.size() - 1;
            }
            try {
                if (state.index != ComboBox::NO_SELECTION) {
                    state.edit_text = state.values[state.index];
                } else if (!state.editable) {
                    state.edit_text.clear();
                }
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            state.refresh();
            return state.publish_state();
        }
    };

    struct ComboBox::Impl::IndexRequest final
        : control_detail::ExtensionRequest {
        explicit IndexRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        std::size_t value = ComboBox::NO_SELECTION;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                value = state.index;
                return ErrorCode::SUCCESS;
            }
            if (value != ComboBox::NO_SELECTION &&
                value >= state.values.size()) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            state.index = value;
            try {
                state.edit_text = value == ComboBox::NO_SELECTION
                                      ? std::string()
                                      : state.values[value];
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            state.refresh();
            return state.publish_state();
        }
    };

    struct ComboBox::Impl::EditableRequest final
        : control_detail::ExtensionRequest {
        explicit EditableRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        bool value = false;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                value = state.editable;
                return ErrorCode::SUCCESS;
            }
            state.editable = value;
            return state.publish_state();
        }
    };

    struct ComboBox::Impl::TextRequest final
        : control_detail::ExtensionRequest {
        explicit TextRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        std::string value;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                try {
                    value = state.edit_text;
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                return ErrorCode::SUCCESS;
            }
            if (!state.editable || !valid_utf8(value)) {
                return state.editable ? ErrorCode::INVALID_ARGUMENT
                                      : ErrorCode::INVALID_STATE;
            }
            state.edit_text.swap(value);
            state.index = ComboBox::NO_SELECTION;
            for (std::size_t index = 0; index < state.values.size(); ++index) {
                if (state.values[index] == state.edit_text) {
                    state.index = index;
                    break;
                }
            }
            state.refresh();
            return state.publish_state();
        }
    };

    ComboBox::ComboBox() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::get(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#ifdef _WIN32
            if (impl_) {
                host->native_paint = &Impl::paint;
            }
#endif
        }
    }

    ComboBox::~ComboBox() noexcept { delete impl_; }

    ErrorCode ComboBox::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode ComboBox::on_observation_attached() noexcept {
        return impl_ ? impl_->publish_state() : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode ComboBox::set_items(
        const std::vector<std::string>& items) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ItemsRequest request(*impl_);
        request.write = true;
        try {
            request.values = items;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ComboBox::items(std::vector<std::string>& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ItemsRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result.swap(request.values);
        }
        return status;
    }

    ErrorCode ComboBox::set_current_index(std::size_t index) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::IndexRequest request(*impl_);
        request.write = true;
        request.value = index;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ComboBox::current_index(std::size_t& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::IndexRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.value;
        }
        return status;
    }

    ErrorCode ComboBox::set_editable(bool editable) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::EditableRequest request(*impl_);
        request.write = true;
        request.value = editable;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ComboBox::is_editable(bool& editable) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::EditableRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            editable = request.value;
        }
        return status;
    }

    ErrorCode ComboBox::set_text(const std::string& text) noexcept {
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

    ErrorCode ComboBox::text(std::string& result) const noexcept {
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

    ErrorCode ComboBox::Impl::select_relative(long long delta) noexcept {
        if (values.empty() || delta == 0) {
            return ErrorCode::INVALID_STATE;
        }
        long long next =
            index == ComboBox::NO_SELECTION
                ? (delta > 0 ? 0 : static_cast<long long>(values.size()) - 1)
                : static_cast<long long>(index) + delta;
        const auto count = static_cast<long long>(values.size());
        while (next < 0) next += count;
        while (next >= count) next -= count;
        index = static_cast<std::size_t>(next);
        try {
            edit_text = values[index];
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        refresh();
        return publish_state();
    }

#ifdef _WIN32
    ErrorCode ComboBox::Impl::open_popup() noexcept {
        if (values.empty() || !host.window) {
            return ErrorCode::INVALID_STATE;
        }
        if (values.size() > static_cast<std::size_t>(UINT_MAX - 1)) {
            return ErrorCode::INVALID_ARGUMENT;
        }

        std::vector<std::wstring> labels;
        try {
            labels.resize(values.size());
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        for (std::size_t index = 0; index < values.size(); ++index) {
            if (!utf8_to_wide(values[index], labels[index])) {
                return ErrorCode::INVALID_ARGUMENT;
            }
        }

        HMENU menu = CreatePopupMenu();
        if (!menu) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        for (std::size_t index = 0; index < labels.size(); ++index) {
            const auto command = static_cast<UINT>(index + 1);
            if (!AppendMenuW(menu, MF_STRING, command, labels[index].c_str())) {
                DestroyMenu(menu);
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            if (index == this->index) {
                (void)CheckMenuItem(menu, command, MF_BYCOMMAND | MF_CHECKED);
            }
        }

        RECT bounds = {};
        const bool positioned = GetWindowRect(host.window, &bounds) != FALSE;
        const int x = positioned ? bounds.left : 0;
        const int y = positioned ? bounds.bottom : 0;
        const UINT command = TrackPopupMenuEx(
            menu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD | TPM_NONOTIFY,
            x, y, host.window, nullptr);
        DestroyMenu(menu);
        if (command == 0 || command > values.size()) {
            return ErrorCode::SUCCESS;
        }

        index = static_cast<std::size_t>(command - 1);
        try {
            edit_text = values[index];
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        refresh();
        return publish_state();
    }
#endif

    ErrorCode ComboBox::Impl::publish_state() noexcept {
        auto result = publish_unsigned(host, "item_count", values.size());
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        result = publish_unsigned(host, "current_index", index);
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        result = host.publish_property("editable", editable ? "true" : "false");
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        return host.publish_property("text", edit_text);
    }

    void ComboBox::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#endif
    }

    void ComboBox::on_mouse_down(const MouseEvent& event) noexcept {
#ifdef _WIN32
        if (event.button == MouseButton::LEFT &&
            impl_->host.contains(event.position)) {
            impl_->pressed = impl_->host.begin_press();
        }
#else
        (void)event;
#endif
    }

    void ComboBox::on_mouse_up(const MouseEvent& event) noexcept {
#ifdef _WIN32
        if (event.button == MouseButton::LEFT && impl_->pressed) {
            const bool inside = impl_->host.contains(event.position);
            impl_->pressed = false;
            (void)impl_->host.release_pointer();
            if (inside) {
                (void)impl_->open_popup();
            }
        }
#else
        (void)event;
#endif
    }

    void ComboBox::on_mouse_capture_lost() noexcept {
        if (impl_) impl_->pressed = false;
    }

    void ComboBox::on_cancel_interaction() noexcept {
        if (impl_) impl_->pressed = false;
    }

    void ComboBox::on_key_down(const KeyEvent& event) noexcept {
#ifdef _WIN32
        if (event.repeat) return;
        if (event.key == VK_RIGHT || event.key == VK_DOWN) {
            (void)impl_->select_relative(1);
        } else if (event.key == VK_LEFT || event.key == VK_UP) {
            (void)impl_->select_relative(-1);
        }
#else
        (void)event;
#endif
    }
}  // namespace view_ferry
