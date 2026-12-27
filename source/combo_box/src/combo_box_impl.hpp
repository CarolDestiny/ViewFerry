// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_COMBO_BOX_IMPL_HPP_
#define VIEW_FERRY_COMBO_BOX_IMPL_HPP_

#include <string>
#include <vector>
#include <view_ferry/combo_box.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#endif

struct view_ferry::ComboBox::Impl {
    struct ItemsRequest;
    struct IndexRequest;
    struct EditableRequest;
    struct TextRequest;

    Impl(ComboBox& owner, control_detail::Backend& backend) noexcept
        : owner(owner), host(backend) {}

    ComboBox& owner;

    control_detail::Backend& host;
    std::vector<ModelItem> values;
    bool keyed = false;
    std::size_t index = ComboBox::NO_SELECTION;
    std::string edit_text;
    bool editable = false;

    void refresh() noexcept;
    ErrorCode publish_state() noexcept;
    ErrorCode publish_state(std::size_t count, std::size_t current,
                            const std::string& text) noexcept;
    ErrorCode replace_items(std::vector<ModelItem>& next,
                            bool with_keys) noexcept;
    bool available(std::size_t position) const noexcept {
        return position < values.size() && values[position].enabled;
    }
    ErrorCode publish_edit(std::size_t previous_index,
                           const std::string& previous_text) noexcept;
    ErrorCode select(std::size_t next_index) noexcept;
    ErrorCode set_edit_text(std::string& value,
                            std::size_t next_caret) noexcept;
    void reset_editor() noexcept;
    static bool valid_utf8(const std::string& text) noexcept;

#if defined(_WIN32) || defined(VIEW_FERRY_X11)
    int text_inset() const noexcept { return host.theme.spacing; }
    int dropdown_width() const noexcept {
        const auto width = 3 * host.theme.spacing;
        return width < 24 ? 24 : width;
    }
    std::uint64_t options_generation = 0;
    bool pressed = false;
    bool selecting = false;
    bool popup_open = false;
    bool popup_cancelled = false;
    std::size_t anchor = 0;
    std::size_t caret = 0;
    float horizontal_offset = 0.0f;
    std::string composition;
    bool composition_active = false;

    bool clear_composition() noexcept {
        const bool active = composition_active;
        composition_active = false;
        composition.clear();
        return active;
    }

    void cancel_popup() noexcept;
    ErrorCode open_popup() noexcept;
    ErrorCode select_from_input(std::size_t next_index) noexcept;
    void select_relative(bool forward) noexcept;
    void edit_key(const KeyEvent& event) noexcept;
    void set_caret(ControlPosition point, bool extend) noexcept;
    void replace_selection(const char* data, std::size_t length) noexcept;
    void edit_clipboard(unsigned key) noexcept;
#endif
#ifdef _WIN32
    ErrorCode text_layout(
        const std::wstring& text, float height,
        Microsoft::WRL::ComPtr<IDWriteTextLayout>& layout) noexcept;
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
    static ErrorCode to_wide(const std::string& value,
                             std::wstring& result) noexcept;
    Microsoft::WRL::ComPtr<IDWriteFactory> write_factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format;
    std::uint64_t text_format_revision = 0;
#elif defined(VIEW_FERRY_X11)
    std::uint64_t edit_generation = 0;
    bool has_keyboard_focus() const noexcept;
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif
};

#endif  // VIEW_FERRY_COMBO_BOX_IMPL_HPP_
