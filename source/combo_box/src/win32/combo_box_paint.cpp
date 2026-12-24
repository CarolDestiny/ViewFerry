// SPDX-License-Identifier: Apache-2.0

#include <dwrite.h>
#include <windows.h>

#include <algorithm>
#include <vector>

#include "../combo_box_impl.hpp"

namespace view_ferry {
    ErrorCode ComboBox::Impl::text_layout(
        const std::wstring& text, float height,
        Microsoft::WRL::ComPtr<IDWriteTextLayout>& layout) noexcept {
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
            text_format_revision = host.theme_revision;
            text_format->SetParagraphAlignment(
                DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            text_format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }

        return SUCCEEDED(write_factory->CreateTextLayout(
                   text.c_str(), static_cast<UINT32>(text.size()),
                   text_format.Get(), 1000000.0f, height,
                   layout.GetAddressOf()))
                   ? ErrorCode::SUCCESS
                   : ErrorCode::WINDOW_OPERATION_FAILED;
    }

    namespace {
        UINT32 utf16_offset(const std::string& value,
                            std::size_t end) noexcept {
            UINT32 units = 0;
            for (std::size_t offset = 0; offset < end; ++offset) {
                const auto byte = static_cast<unsigned char>(value[offset]);
                if ((byte & 0xc0u) != 0x80u) {
                    units += byte >= 0xf0 ? 2u : 1u;
                }
            }
            return units;
        }

        ErrorCode highlight(control_detail::Backend& host,
                            ID2D1HwndRenderTarget& target,
                            IDWriteTextLayout& layout, UINT32 first,
                            UINT32 last, D2D1_POINT_2F origin) noexcept {
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
            const auto result =
                host.solid_brush(D2D1::ColorF(host.theme.selection), brush);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            UINT32 count = 0;
            (void)layout.HitTestTextRange(first, last - first, origin.x,
                                          origin.y, nullptr, 0, &count);
            try {
                std::vector<DWRITE_HIT_TEST_METRICS> parts(count);
                if (count == 0 || FAILED(layout.HitTestTextRange(
                                      first, last - first, origin.x, origin.y,
                                      parts.data(), count, &count))) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                for (const auto& part : parts) {
                    target.FillRectangle(
                        D2D1::RectF(part.left, part.top, part.left + part.width,
                                    part.top + part.height),
                        brush.Get());
                }
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            return ErrorCode::SUCCESS;
        }
    }  // namespace

    ErrorCode ComboBox::Impl::paint(Control& control,
                                    ID2D1HwndRenderTarget& target,
                                    const RECT& client) noexcept {
        auto& state = *static_cast<ComboBox&>(control).impl_;
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        const auto& style = state.host.theme;
        const bool enabled = state.host.accepts_input();
        const int inset = state.text_inset();
        const int dropdown = state.dropdown_width();
        const auto background_result = state.host.fill_background(
            client, D2D1::ColorF(state.host.theme.background));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        if (width <= 2 || height <= 2) {
            return ErrorCode::SUCCESS;
        }

        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        auto brush_result = state.host.solid_brush(
            D2D1::ColorF(enabled ? (state.pressed || state.popup_open
                                        ? style.pressed
                                        : state.host.hover_color(style.surface,
                                                                 style.hover))
                                 : style.disabled),
            brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        const auto box = D2D1::RoundedRect(
            D2D1::RectF(1.0f, 1.0f, static_cast<float>(width - 1),
                        static_cast<float>(height - 1)),
            style.radius, style.radius);
        target.FillRoundedRectangle(box, brush.Get());
        brush.Reset();
        const bool focused = enabled && GetFocus() == state.host.window;
        brush_result = state.host.solid_brush(
            D2D1::ColorF(focused ? style.focus : style.border), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.DrawRoundedRectangle(box, brush.Get(), 1.0f);
        const float center_x =
            static_cast<float>((std::max)(width - dropdown / 2, width / 2));
        const float center_y = static_cast<float>(height) / 2.0f;
        target.DrawLine(D2D1::Point2F(center_x - 4.0f, center_y - 2.0f),
                        D2D1::Point2F(center_x, center_y + 2.0f), brush.Get(),
                        1.5f);
        target.DrawLine(D2D1::Point2F(center_x, center_y + 2.0f),
                        D2D1::Point2F(center_x + 4.0f, center_y - 2.0f),
                        brush.Get(), 1.5f);

        const bool editing = focused && state.editable && !state.popup_open;
        if (width <= inset + dropdown || height <= 6 ||
            (!editing && state.edit_text.empty())) {
            return ErrorCode::SUCCESS;
        }
        const auto bounds = D2D1::RectF(static_cast<float>(inset), 1.0f,
                                        static_cast<float>(width - dropdown),
                                        static_cast<float>(height - 1));
        std::wstring text;
        auto result = to_wide(state.edit_text, text);
        if (result != ErrorCode::SUCCESS) {
            return result;
        }

        UINT32 caret = utf16_offset(state.edit_text, state.caret);
        const UINT32 anchor = utf16_offset(state.edit_text, state.anchor);
        const UINT32 first = (std::min)(anchor, caret);
        UINT32 last = (std::max)(anchor, caret);
        if (editing && !state.composition.empty()) {
            std::wstring preview;
            result = to_wide(state.composition, preview);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            try {
                text.replace(first, last - first, preview);
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            caret = last = first + static_cast<UINT32>(preview.size());
        }

        Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
        result = state.text_layout(text, bounds.bottom - bounds.top, layout);
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        float caret_x = 0.0f;
        DWRITE_HIT_TEST_METRICS metrics = {};
        if (editing && !text.empty()) {
            float y = 0.0f;
            if (FAILED(layout->HitTestTextPosition(caret, FALSE, &caret_x, &y,
                                                   &metrics))) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
        }
        const float viewport = bounds.right - bounds.left;
        if (editing) {
            const float minimum = (std::max)(0.0f, caret_x - viewport + 1.0f);
            state.horizontal_offset =
                (std::max)(minimum,
                           (std::min)(caret_x, state.horizontal_offset));
        } else {
            state.horizontal_offset = 0.0f;
        }
        const auto origin =
            D2D1::Point2F(bounds.left - state.horizontal_offset, bounds.top);

        brush.Reset();
        result = state.host.solid_brush(
            D2D1::ColorF(enabled ? style.text : style.disabled_text), brush);
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        target.PushAxisAlignedClip(bounds, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        if (editing && first < last) {
            result = highlight(state.host, target, *layout.Get(), first, last,
                               origin);
        }
        if (result == ErrorCode::SUCCESS) {
            target.DrawTextLayout(origin, layout.Get(), brush.Get());
            if (editing) {
                caret_x += origin.x;
                target.DrawLine(D2D1::Point2F(caret_x, bounds.top + 3.0f),
                                D2D1::Point2F(caret_x, bounds.bottom - 3.0f),
                                brush.Get());
            }
        }
        target.PopAxisAlignedClip();
        return result;
    }
}  // namespace view_ferry
