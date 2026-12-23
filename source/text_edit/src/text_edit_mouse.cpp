// SPDX-License-Identifier: Apache-2.0

#ifdef _WIN32
#include <dwrite.h>
#include <windows.h>

#include <algorithm>
#include <climits>
#include <memory>
#include <new>

#include "text_edit_impl.hpp"

namespace view_ferry {
    namespace {
        std::size_t byte_offset(const std::string& value,
                                std::size_t code_point) noexcept {
            std::size_t count = 0;
            std::size_t offset = 0;
            while (offset < value.size() && count < code_point) {
                ++offset;
                while (offset < value.size() &&
                       (static_cast<unsigned char>(value[offset]) & 0xc0u) ==
                           0x80u) {
                    ++offset;
                }
                ++count;
            }
            return offset;
        }

        std::size_t code_point_from_utf16(const std::string& value,
                                          UINT32 position) noexcept {
            std::size_t code_point = 0;
            while (code_point < value.size()) {
                const auto current = byte_offset(value, code_point);
                const auto next = byte_offset(value, code_point + 1);
                if (next == current) {
                    break;
                }
                const int units = MultiByteToWideChar(
                    CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                    static_cast<int>(next), nullptr, 0);
                if (units <= 0 || static_cast<UINT32>(units) > position) {
                    break;
                }
                ++code_point;
            }
            return code_point;
        }
    }  // namespace

    bool TextEdit::Impl::ensure_text_layout(
        Impl& state,
        Microsoft::WRL::ComPtr<IDWriteTextLayout>& layout) noexcept {
        if (state.value.size() > INT_MAX) {
            return false;
        }
        std::unique_ptr<wchar_t[]> text;
        const int length = static_cast<int>(state.value.size());
        int count = 0;
        if (length > 0) {
            text.reset(new (std::nothrow)
                           wchar_t[static_cast<std::size_t>(length) + 1]);
            if (!text) {
                return false;
            }
            count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                        state.value.data(), length, text.get(),
                                        length);
            if (!count) {
                return false;
            }
            text[count] = L'\0';
        }
        if (!state.write_factory) {
            if (FAILED(DWriteCreateFactory(
                    DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                    reinterpret_cast<IUnknown**>(
                        state.write_factory.GetAddressOf())))) {
                return false;
            }
        }
        if (!state.text_format) {
            if (FAILED(state.write_factory->CreateTextFormat(
                    L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                    14.0f, L"", state.text_format.GetAddressOf()))) {
                return false;
            }
            state.text_format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            state.text_format->SetParagraphAlignment(
                DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            state.text_format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
        const float width = 1000000.0f;
        const float height =
            (std::max)(1.0f, static_cast<float>(state.host.size.height - 6));
        return SUCCEEDED(state.write_factory->CreateTextLayout(
            count > 0 ? text.get() : L"", static_cast<UINT32>(count),
            state.text_format.Get(), width, height, layout.GetAddressOf()));
    }

    bool TextEdit::Impl::update_horizontal_offset(
        Impl& state, const std::string& value, std::size_t caret,
        IDWriteTextLayout& layout, float viewport_width) noexcept {
        if (value.size() > INT_MAX || viewport_width <= 0.0f) {
            return false;
        }
        const auto byte_end = byte_offset(value, caret);
        const int utf16 =
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                                static_cast<int>(byte_end), nullptr, 0);
        if (utf16 < 0) {
            return false;
        }
        FLOAT caret_x = 0.0f;
        FLOAT caret_y = 0.0f;
        DWRITE_HIT_TEST_METRICS caret_metrics = {};
        if (FAILED(layout.HitTestTextPosition(static_cast<UINT32>(utf16), FALSE,
                                              &caret_x, &caret_y,
                                              &caret_metrics))) {
            return false;
        }
        DWRITE_TEXT_METRICS metrics = {};
        if (FAILED(layout.GetMetrics(&metrics))) {
            return false;
        }
        const float max_offset =
            (std::max)(0.0f, metrics.widthIncludingTrailingWhitespace -
                                 viewport_width);
        float offset = state.horizontal_offset;
        if (caret_x < offset) {
            offset = caret_x;
        } else if (caret_x > offset + viewport_width - 1.0f) {
            offset = caret_x - viewport_width + 1.0f;
        }
        state.horizontal_offset =
            (std::max)(0.0f, (std::min)(offset, max_offset));
        return true;
    }

    bool TextEdit::Impl::point_to_code_point(Impl& state, ControlPosition point,
                                             std::size_t& result) noexcept {
        Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
        if (!ensure_text_layout(state, layout)) {
            return false;
        }
        const auto caret = state.selection_reversed ? state.selection_start
                                                    : state.selection_end;
        const float viewport_width =
            (std::max)(1.0f, static_cast<float>(state.host.size.width - 20));
        if (!update_horizontal_offset(state, state.value, caret, *layout.Get(),
                                      viewport_width)) {
            return false;
        }
        BOOL trailing = FALSE;
        DWRITE_HIT_TEST_METRICS metrics = {};
        BOOL inside = FALSE;
        const auto hit = layout->HitTestPoint(
            (std::max)(0.0f, static_cast<float>(point.x - 10) +
                                 state.horizontal_offset),
            (std::max)(0.0f, static_cast<float>(point.y - 3)), &trailing,
            &inside, &metrics);
        if (FAILED(hit)) {
            return false;
        }
        UINT32 position = metrics.textPosition;
        if (trailing) {
            position += metrics.length;
        }
        result = code_point_from_utf16(state.value, position);
        return true;
    }

    void TextEdit::Impl::update_drag_selection(Impl& state,
                                               ControlPosition point) noexcept {
        std::size_t caret = 0;
        if (!point_to_code_point(state, point, caret)) {
            return;
        }
        state.selection_extending = true;
        if (caret < state.drag_anchor) {
            state.selection_start = caret;
            state.selection_end = state.drag_anchor;
            state.selection_reversed = true;
        } else {
            state.selection_start = state.drag_anchor;
            state.selection_end = caret;
            state.selection_reversed = false;
        }
        Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
        if (ensure_text_layout(state, layout)) {
            const auto active_caret = state.selection_reversed
                                          ? state.selection_start
                                          : state.selection_end;
            const float viewport_width =
                (std::max)(1.0f,
                           static_cast<float>(state.host.size.width - 20));
            update_horizontal_offset(state, state.value, active_caret,
                                     *layout.Get(), viewport_width);
        }
        state.refresh();
    }

    void TextEdit::on_mouse_down(const MouseEvent& event) noexcept {
        if (event.button != MouseButton::LEFT || impl_->dragging ||
            !impl_->host.contains(event.position)) {
            return;
        }
        if (!impl_->host.begin_press()) {
            return;
        }
        impl_->composition.clear();
        impl_->composition_active = false;
        std::size_t caret = 0;
        if (!Impl::point_to_code_point(*impl_, event.position, caret)) {
            impl_->host.release_pointer();
            return;
        }
        impl_->dragging = true;
        impl_->drag_anchor = caret;
        impl_->selection_start = caret;
        impl_->selection_end = caret;
        impl_->selection_anchor = caret;
        impl_->selection_extending = true;
        impl_->selection_reversed = false;
        impl_->refresh();
    }

    void TextEdit::on_mouse_move(const MouseEvent& event) noexcept {
        if (impl_->dragging) {
            Impl::update_drag_selection(*impl_, event.position);
        }
    }

    void TextEdit::on_mouse_up(const MouseEvent& event) noexcept {
        if (event.button != MouseButton::LEFT || !impl_->dragging) {
            return;
        }
        impl_->dragging = false;
        impl_->host.release_pointer();
        impl_->host.track_pointer(event.position);
        impl_->refresh();
    }

    void TextEdit::on_mouse_capture_lost() noexcept {
        impl_->dragging = false;
        impl_->refresh();
    }
}  // namespace view_ferry
#else

#include "text_edit_impl.hpp"

namespace view_ferry {
    void TextEdit::on_mouse_down(const MouseEvent&) noexcept {}

    void TextEdit::on_mouse_move(const MouseEvent&) noexcept {}

    void TextEdit::on_mouse_up(const MouseEvent&) noexcept {}

    void TextEdit::on_mouse_capture_lost() noexcept {}
}  // namespace view_ferry
#endif
