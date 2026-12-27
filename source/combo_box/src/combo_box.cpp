// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>
#include <unordered_set>

#include "combo_box_impl.hpp"

namespace view_ferry {
    constexpr std::size_t ComboBox::NO_SELECTION;

    bool ComboBox::Impl::valid_utf8(const std::string& text) noexcept {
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

    namespace {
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
        enum class Kind { SET_ITEMS, SET_OPTIONS, LABELS, OPTIONS, SELECTED };

        ItemsRequest(Impl& state, Kind kind) noexcept
            : state(state), kind(kind) {}

        Impl& state;
        Kind kind;
        std::vector<ModelItem> options;
        std::vector<std::string> labels;
        ModelItem selection;

        ErrorCode apply() noexcept override {
            try {
                switch (kind) {
                    case Kind::SET_ITEMS:
                    case Kind::SET_OPTIONS:
                        return state.replace_items(options,
                                                   kind == Kind::SET_OPTIONS);
                    case Kind::LABELS:
                        labels.reserve(state.values.size());
                        for (const auto& option : state.values) {
                            labels.push_back(option.text);
                        }
                        break;
                    case Kind::OPTIONS:
                        options = state.values;
                        break;
                    case Kind::SELECTED:
                        if (!state.available(state.index)) {
                            return ErrorCode::INVALID_STATE;
                        }
                        selection = state.values[state.index];
                        break;
                }
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            return ErrorCode::SUCCESS;
        }
    };

    ErrorCode ComboBox::Impl::replace_items(std::vector<ModelItem>& next,
                                            bool with_keys) noexcept {
        std::size_t next_index = NO_SELECTION;
        std::string next_text;
        try {
            std::unordered_set<std::string> keys;
            if (with_keys) {
                keys.reserve(next.size());
            }
            for (const auto& option : next) {
                if (!valid_utf8(option.text) ||
                    (with_keys &&
                     (option.key.empty() ||
                      option.key.find('\0') != std::string::npos ||
                      option.text.find('\0') != std::string::npos ||
                      !valid_utf8(option.key) ||
                      !keys.emplace(option.key).second))) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
            }
            if (index != NO_SELECTION) {
                if (with_keys && keyed) {
                    const auto& previous_key = values[index].key;
                    for (std::size_t i = 0; i < next.size(); ++i) {
                        if (next[i].key == previous_key) {
                            if (next[i].enabled) {
                                next_index = i;
                            }
                            break;
                        }
                    }
                } else if (!with_keys && !next.empty()) {
                    next_index = (std::min)(index, next.size() - 1);
                }
            }
            if (next_index != NO_SELECTION) {
                next_text = next[next_index].text;
            } else if (editable && (!with_keys || index == NO_SELECTION)) {
                next_text = edit_text;
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }

        // Leave the control untouched if publishing a field fails. The
        // observation stream records each property independently.
        const auto status = publish_state(next.size(), next_index, next_text);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        values.swap(next);
        keyed = with_keys;
        index = next_index;
        edit_text.swap(next_text);
        reset_editor();
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        ++options_generation;
#ifdef _WIN32
        host.pending_high_surrogate = 0;
#endif
        const bool gesture = pressed || selecting;
        pressed = selecting = false;
        cancel_popup();
        if (gesture) {
            (void)host.release_pointer();
        }
#endif
        refresh();
        return ErrorCode::SUCCESS;
    }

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
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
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
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            state.cancel_popup();
#endif
#ifdef _WIN32
            ++state.host.composition_generation;
#endif
            return state.set_edit_text(value, value.size());
        }
    };

    ComboBox::ComboBox() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*this, *host);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            if (impl_) {
                host->native_paint = &Impl::paint;
#ifdef _WIN32
                host->animate_on_hover = true;
#endif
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
        Impl::ItemsRequest request(*impl_, Impl::ItemsRequest::Kind::SET_ITEMS);
        try {
            request.options.resize(items.size());
            for (std::size_t i = 0; i < items.size(); ++i) {
                request.options[i].text = items[i];
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ComboBox::items(std::vector<std::string>& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ItemsRequest request(*impl_, Impl::ItemsRequest::Kind::LABELS);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result.swap(request.labels);
        }
        return status;
    }

    ErrorCode ComboBox::set_options(
        const std::vector<ModelItem>& options) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ItemsRequest request(*impl_,
                                   Impl::ItemsRequest::Kind::SET_OPTIONS);
        try {
            request.options = options;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ComboBox::options(std::vector<ModelItem>& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ItemsRequest request(*impl_, Impl::ItemsRequest::Kind::OPTIONS);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result.swap(request.options);
        }
        return status;
    }

    ErrorCode ComboBox::selected_item(ModelItem& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ItemsRequest request(*impl_, Impl::ItemsRequest::Kind::SELECTED);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result.key.swap(request.selection.key);
            result.text.swap(request.selection.text);
            result.enabled = request.selection.enabled;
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
        if (next_index != NO_SELECTION && !available(next_index)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        std::string next_text;
        try {
            if (next_index != NO_SELECTION) {
                next_text = values[next_index].text;
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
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
            if (values[position].enabled &&
                values[position].text == edit_text) {
                index = position;
                break;
            }
        }
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
#ifdef VIEW_FERRY_X11
        ++edit_generation;
#endif
        anchor = caret = next_caret;
        clear_composition();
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
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
#ifdef _WIN32
        ++host.composition_generation;
#else
        ++edit_generation;
#endif
        anchor = caret = edit_text.size();
        horizontal_offset = 0.0f;
        clear_composition();
#endif
    }

    ErrorCode ComboBox::Impl::publish_state() noexcept {
        return publish_state(values.size(), index, edit_text);
    }

    ErrorCode ComboBox::Impl::publish_state(std::size_t count,
                                            std::size_t current,
                                            const std::string& text) noexcept {
        std::string count_value, index_value;
        try {
            count_value = std::to_string(count);
            index_value = std::to_string(current);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        auto result = host.publish_property("item_count", count_value);
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        result = host.publish_property("current_index", index_value);
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        result = host.publish_property("editable", editable ? "true" : "false");
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        return host.publish_property("text", text);
    }

    void ComboBox::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }

#if !defined(_WIN32) && !defined(VIEW_FERRY_X11)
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
