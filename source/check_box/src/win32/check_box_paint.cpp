// SPDX-License-Identifier: Apache-2.0

#include <dwrite.h>
#include <windows.h>

#include <algorithm>
#include <climits>
#include <memory>
#include <new>

#include "../check_box_impl.hpp"

namespace view_ferry {
    ErrorCode CheckBox::Impl::paint(Control& control,
                                    ID2D1HwndRenderTarget& target,
                                    const RECT& client) noexcept {
        auto& state = *static_cast<CheckBox&>(control).impl_;
        const auto background_result = state.host.fill_background(
            client, D2D1::ColorF(state.host.theme.background));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 4 || height <= 4) {
            return ErrorCode::SUCCESS;
        }
        const float box =
            (std::min)(16.0f,
                       static_cast<float>((std::min)(height, width) - 4));
        const float top = (static_cast<float>(height) - box) / 2.0f;
        const auto radius = (std::min)(state.host.theme.radius, box / 2.0f);
        const auto square = D2D1::RoundedRect(
            D2D1::RectF(2.0f, top, 2.0f + box, top + box), radius, radius);
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        const auto& style = state.host.theme;
        const bool enabled = state.host.accepts_input();
        const auto tone =
            enabled ? (state.press != Press::NONE
                           ? style.focus
                           : state.host.hover_color(style.muted, style.focus))
                    : style.track;
        auto brush_result = state.host.solid_brush(D2D1::ColorF(tone), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.FillRoundedRectangle(square, brush.Get());
        if (state.checked) {
            brush.Reset();
            brush_result = state.host.solid_brush(
                D2D1::ColorF(enabled ? style.accent : style.disabled_text),
                brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            target.FillRoundedRectangle(square, brush.Get());
            brush.Reset();
            brush_result =
                state.host.solid_brush(D2D1::ColorF(style.on_accent), brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            target.DrawLine(
                D2D1::Point2F(2.0f + box * 0.19f, top + box * 0.52f),
                D2D1::Point2F(2.0f + box * 0.42f, top + box * 0.78f),
                brush.Get(), 2.0f);
            target.DrawLine(
                D2D1::Point2F(2.0f + box * 0.42f, top + box * 0.78f),
                D2D1::Point2F(2.0f + box * 0.86f, top + box * 0.25f),
                brush.Get(), 2.0f);
        }
        if (enabled && GetFocus() == state.host.window) {
            brush_result =
                state.host.solid_brush(D2D1::ColorF(style.focus), brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            target.DrawRoundedRectangle(square, brush.Get(), 1.5f);
        }
        const auto inset = static_cast<float>(18 + style.spacing);
        if (state.label.empty() || width - 2 <= inset) {
            return ErrorCode::SUCCESS;
        }
        if (state.label.size() > INT_MAX) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const int length = static_cast<int>(state.label.size());
        std::unique_ptr<wchar_t[]> text(
            new (std::nothrow) wchar_t[static_cast<std::size_t>(length) + 1]);
        if (!text) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const int count =
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                state.label.data(), length, text.get(), length);
        if (!count) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        text[count] = L'\0';
        if (!state.write_factory) {
            const auto result = DWriteCreateFactory(
                DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown**>(
                    state.write_factory.GetAddressOf()));
            if (FAILED(result)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
        }
        if (state.text_format_revision != state.host.theme_revision) {
            state.text_format.Reset();
        }
        if (!state.text_format) {
            if (FAILED(state.write_factory->CreateTextFormat(
                    state.host.theme.font_family, nullptr,
                    DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                    DWRITE_FONT_STRETCH_NORMAL, state.host.theme.font_size, L"",
                    state.text_format.GetAddressOf()))) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            state.text_format_revision = state.host.theme_revision;
            state.text_format->SetParagraphAlignment(
                DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> text_brush;
        brush_result = state.host.solid_brush(
            D2D1::ColorF(enabled ? style.text : style.disabled_text),
            text_brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        const auto bounds =
            D2D1::RectF(inset, 2.0f, static_cast<float>(width - 2),
                        static_cast<float>(height - 2));
        target.DrawText(text.get(), static_cast<UINT32>(count),
                        state.text_format.Get(), bounds, text_brush.Get(),
                        D2D1_DRAW_TEXT_OPTIONS_CLIP);
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
