// SPDX-License-Identifier: Apache-2.0

#include <dwrite.h>
#include <windows.h>

#include <algorithm>
#include <climits>
#include <memory>
#include <new>
#include <vector>

#include "../text_edit_impl.hpp"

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

        std::size_t code_point_count(const std::string& text) noexcept {
            std::size_t count = 0;
            for (unsigned char byte : text) {
                if ((byte & 0xc0u) != 0x80u) {
                    ++count;
                }
            }
            return count;
        }
    }  // namespace

    ErrorCode TextEdit::Impl::text_layout(
        const std::string& presented, float height,
        Microsoft::WRL::ComPtr<IDWriteTextLayout>& layout) noexcept {
        if (presented.size() > INT_MAX) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const int length = static_cast<int>(presented.size());
        std::unique_ptr<wchar_t[]> text;
        int count = 0;
        if (length != 0) {
            text.reset(new (std::nothrow) wchar_t[length]);
            if (!text) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                        presented.data(), length, text.get(),
                                        length);
            if (!count) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
        }
        if (!write_factory &&
            FAILED(DWriteCreateFactory(
                DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown**>(write_factory.GetAddressOf())))) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        if (text_format_revision != host.theme_revision) {
            text_format.Reset();
        }
        if (!text_format) {
            if (FAILED(write_factory->CreateTextFormat(
                    host.theme.font_family, nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                    host.theme.font_size, L"", text_format.GetAddressOf()))) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            text_format->SetParagraphAlignment(
                DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            text_format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            text_format_revision = host.theme_revision;
        }
        const auto result = write_factory->CreateTextLayout(
            count != 0 ? text.get() : L"", static_cast<UINT32>(count),
            text_format.Get(), 1000000.0f, height, layout.GetAddressOf());
        return SUCCEEDED(result) ? ErrorCode::SUCCESS
                                 : ErrorCode::WINDOW_OPERATION_FAILED;
    }

    ErrorCode TextEdit::Impl::paint(Control& control,
                                    ID2D1HwndRenderTarget& target,
                                    const RECT& client) noexcept {
        auto& state = *static_cast<TextEdit&>(control).impl_;
        const auto background_result = state.host.fill_background(
            client, D2D1::ColorF(state.host.theme.background));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        if (client.right <= 2 || client.bottom <= 2) {
            return ErrorCode::SUCCESS;
        }

        const auto& style = state.host.theme;
        const bool enabled = state.host.accepts_input();
        const bool focused = enabled && GetFocus() == state.host.window;
        const auto bounds = D2D1::RoundedRect(
            D2D1::RectF(1.0f, 1.0f, static_cast<float>(client.right - 1),
                        static_cast<float>(client.bottom - 1)),
            style.radius, style.radius);
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        auto brush_result = state.host.solid_brush(
            D2D1::ColorF(enabled ? style.surface : style.disabled), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.FillRoundedRectangle(bounds, brush.Get());
        brush.Reset();
        const auto border =
            focused
                ? style.focus
                : (enabled ? state.host.hover_color(style.border, style.focus)
                           : style.border);
        brush_result = state.host.solid_brush(D2D1::ColorF(border), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.DrawRoundedRectangle(bounds, brush.Get(), focused ? 1.5f : 1.0f);

        const int inset = state.horizontal_inset();
        if (client.right <= 2 * inset || client.bottom <= 2 * VERTICAL_INSET) {
            return ErrorCode::SUCCESS;
        }
        std::string display_value;
        const std::string* presented = &state.value;
        std::size_t composition_caret = state.selection_end;
        if (state.composition_active) {
            const auto start = byte_offset(state.value, state.selection_start);
            const auto end = byte_offset(state.value, state.selection_end);
            try {
                display_value.reserve(state.value.size() - (end - start) +
                                      state.composition.size());
                display_value.append(state.value, 0, start);
                display_value.append(state.composition);
                display_value.append(state.value, end, std::string::npos);
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            presented = &display_value;
            composition_caret =
                state.selection_start + code_point_count(state.composition);
        }
        const auto text_bounds = D2D1::RectF(
            static_cast<float>(inset), static_cast<float>(VERTICAL_INSET),
            static_cast<float>(client.right - inset),
            static_cast<float>(client.bottom - VERTICAL_INSET));
        Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
        if (!presented->empty() || focused) {
            const auto result = state.text_layout(
                *presented, text_bounds.bottom - text_bounds.top, layout);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
        }
        float horizontal_offset = 0.0f;
        if (layout) {
            const auto caret =
                state.composition_active
                    ? composition_caret
                    : (state.selection_reversed ? state.selection_start
                                                : state.selection_end);
            if (!update_horizontal_offset(
                    state, *presented, caret, *layout.Get(),
                    text_bounds.right - text_bounds.left)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            horizontal_offset = state.horizontal_offset;
        }
        const auto draw_bounds = D2D1::RectF(
            text_bounds.left - horizontal_offset, text_bounds.top,
            text_bounds.right - horizontal_offset, text_bounds.bottom);
        if (!layout) {
            return ErrorCode::SUCCESS;
        }

        target.PushAxisAlignedClip(text_bounds,
                                   D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        const auto draw_failure = [&target](ErrorCode status) noexcept {
            target.PopAxisAlignedClip();
            return status;
        };
        if (focused && !state.composition_active &&
            state.selection_start != state.selection_end) {
            const auto start_byte =
                byte_offset(*presented, state.selection_start);
            const auto end_byte = byte_offset(*presented, state.selection_end);
            const int start_utf16 = MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, presented->data(),
                static_cast<int>(start_byte), nullptr, 0);
            const int end_utf16 = MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, presented->data(),
                static_cast<int>(end_byte), nullptr, 0);
            if (start_utf16 < 0 || end_utf16 < start_utf16) {
                return draw_failure(ErrorCode::WINDOW_OPERATION_FAILED);
            }
            const auto start = static_cast<UINT32>(start_utf16);
            const auto length = static_cast<UINT32>(end_utf16 - start_utf16);
            UINT actual = 0;
            (void)layout->HitTestTextRange(start, length, draw_bounds.left,
                                           draw_bounds.top, nullptr, 0,
                                           &actual);
            if (actual == 0) {
                return draw_failure(ErrorCode::WINDOW_OPERATION_FAILED);
            }
            brush.Reset();
            brush_result =
                state.host.solid_brush(D2D1::ColorF(style.selection), brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return draw_failure(brush_result);
            }
            try {
                std::vector<DWRITE_HIT_TEST_METRICS> parts(actual);
                if (FAILED(layout->HitTestTextRange(
                        start, length, draw_bounds.left, draw_bounds.top,
                        parts.data(), actual, &actual))) {
                    return draw_failure(ErrorCode::WINDOW_OPERATION_FAILED);
                }
                for (UINT index = 0; index < actual; ++index) {
                    const auto& part = parts[index];
                    target.FillRectangle(
                        D2D1::RectF(part.left, part.top, part.left + part.width,
                                    part.top + part.height),
                        brush.Get());
                }
            } catch (...) {
                return draw_failure(ErrorCode::OUT_OF_MEMORY);
            }
        }
        brush.Reset();
        brush_result = state.host.solid_brush(
            D2D1::ColorF(enabled ? style.text : style.disabled_text), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return draw_failure(brush_result);
        }
        target.DrawTextLayout(D2D1::Point2F(draw_bounds.left, draw_bounds.top),
                              layout.Get(), brush.Get());
        if (focused) {
            float caret_x = draw_bounds.left;
            const auto caret =
                state.composition_active
                    ? composition_caret
                    : (state.selection_reversed ? state.selection_start
                                                : state.selection_end);
            if (!presented->empty()) {
                const auto caret_byte = byte_offset(*presented, caret);
                const int caret_utf16 = MultiByteToWideChar(
                    CP_UTF8, MB_ERR_INVALID_CHARS, presented->data(),
                    static_cast<int>(caret_byte), nullptr, 0);
                if (caret_utf16 < 0) {
                    return draw_failure(ErrorCode::WINDOW_OPERATION_FAILED);
                }
                FLOAT point_x = 0.0f;
                FLOAT point_y = 0.0f;
                DWRITE_HIT_TEST_METRICS caret_metrics = {};
                if (FAILED(layout->HitTestTextPosition(
                        static_cast<UINT32>(caret_utf16), FALSE, &point_x,
                        &point_y, &caret_metrics))) {
                    return draw_failure(ErrorCode::WINDOW_OPERATION_FAILED);
                }
                caret_x += point_x;
            }
            caret_x = (std::max)(text_bounds.left,
                                 (std::min)(caret_x, text_bounds.right - 1.0f));
            brush.Reset();
            brush_result = state.host.solid_brush(
                D2D1::ColorF(state.host.theme.focus), brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return draw_failure(brush_result);
            }
            target.DrawLine(D2D1::Point2F(caret_x, text_bounds.top),
                            D2D1::Point2F(caret_x, text_bounds.bottom),
                            brush.Get(), 1.0f);
        }
        target.PopAxisAlignedClip();
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
