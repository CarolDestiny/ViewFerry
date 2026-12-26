// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>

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
            std::size_t next_index = state.index;
            if (next_index != NO_SELECTION && next_index >= values.size()) {
                next_index = values.empty() ? NO_SELECTION : values.size() - 1;
            }
            std::string next_text;
            try {
                if (next_index != NO_SELECTION) {
                    next_text = values[next_index];
                } else if (state.editable) {
                    next_text = state.edit_text;
                }
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
#ifdef _WIN32
            state.cancel_popup();
#endif
            state.values.swap(values);
            state.index = next_index;
            state.edit_text.swap(next_text);
            state.reset_editor();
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
            return state.select(value);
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
            if (state.editable != value) {
#ifdef _WIN32
                state.cancel_popup();
                if (state.selecting || state.pressed) {
                    state.selecting = state.pressed = false;
                    (void)state.host.release_pointer();
                }
#endif
                state.editable = value;
                state.reset_editor();
                state.refresh();
            }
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
#ifdef _WIN32
            state.cancel_popup();
            ++state.host.composition_generation;
#endif
            return state.set_edit_text(value, value.size());
        }
    };

    ComboBox::ComboBox() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*this, *host);
#ifdef _WIN32
            if (impl_) {
                host->native_paint = &Impl::paint;
                host->animate_on_hover = true;
            }
#endif
        }
    }

    ComboBox::~ComboBox() noexcept { delete impl_; }

    ErrorCode ComboBox::on_measure(int available_width,
                                   ControlSize& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto status = impl_->host.measure_text(
            {}, available_width, 2 * impl_->host.theme.spacing + 24,
            2 * impl_->host.theme.spacing, result);
        if (status == ErrorCode::SUCCESS) {
            result.height = (std::max)(result.height, 30);
            result.width = (std::min)(available_width, 160);
        }
        return status;
    }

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

    ErrorCode ComboBox::Impl::select(std::size_t next_index) noexcept {
        if (next_index != NO_SELECTION && next_index >= values.size()) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        std::string next_text;
        try {
            if (next_index != NO_SELECTION) {
                next_text = values[next_index];
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
#ifdef _WIN32
        cancel_popup();
#endif
        const auto previous = index;
        index = next_index;
        edit_text.swap(next_text);
        reset_editor();
        refresh();
        return publish_edit(previous, next_text);
    }

    ErrorCode ComboBox::Impl::set_edit_text(std::string& value,
                                            std::size_t next_caret) noexcept {
        const auto previous = index;
        edit_text.swap(value);
        index = NO_SELECTION;
        for (std::size_t position = 0; position < values.size(); ++position) {
            if (values[position] == edit_text) {
                index = position;
                break;
            }
        }
#ifdef _WIN32
        anchor = caret = next_caret;
        composition.clear();
#else
        (void)next_caret;
#endif
        refresh();
        return publish_edit(previous, value);
    }

    ErrorCode ComboBox::Impl::publish_edit(
        std::size_t previous_index, const std::string& previous_text) noexcept {
        if (index != previous_index) {
            const auto result = publish_unsigned(host, "current_index", index);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
        }
        return edit_text == previous_text
                   ? ErrorCode::SUCCESS
                   : host.publish_property("text", edit_text);
    }

    void ComboBox::Impl::reset_editor() noexcept {
#ifdef _WIN32
        ++host.composition_generation;
        anchor = caret = edit_text.size();
        horizontal_offset = 0.0f;
        composition.clear();
#endif
    }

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

#ifndef _WIN32
    void ComboBox::on_mouse_down(const MouseEvent&) noexcept {}
    void ComboBox::on_mouse_move(const MouseEvent&) noexcept {}
    void ComboBox::on_mouse_up(const MouseEvent&) noexcept {}
    void ComboBox::on_mouse_capture_lost() noexcept {}
    void ComboBox::on_cancel_interaction() noexcept {}
    void ComboBox::on_key_down(const KeyEvent&) noexcept {}
    void ComboBox::on_text_input(const TextInputEvent&) noexcept {}
    void ComboBox::on_text_composition(const TextCompositionEvent&) noexcept {}
#endif
}  // namespace view_ferry
