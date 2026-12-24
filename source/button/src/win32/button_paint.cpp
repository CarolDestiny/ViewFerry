// SPDX-License-Identifier: Apache-2.0

#include <dwrite.h>
#include <windows.h>

#include <algorithm>
#include <climits>
#include <memory>
#include <new>
#include <string>

#include "../button_impl.hpp"

namespace view_ferry {
    ErrorCode Button::Impl::paint(Control& control,
                                  ID2D1HwndRenderTarget& target,
                                  const RECT& client) noexcept {
        auto& state = *static_cast<Button&>(control).impl_;
        const auto& style = state.host.theme;
        const bool enabled = state.host.accepts_input();
        const bool down = state.press == Press::MOUSE
                              ? state.hovered
                              : state.press != Press::NONE;
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 2 || height <= 2) {
            return ErrorCode::SUCCESS;
        }
        const auto bounds = D2D1::RoundedRect(
            D2D1::RectF(1.0f, 1.0f, static_cast<float>(client.right - 1),
                        static_cast<float>(client.bottom - 1)),
            style.radius, style.radius);
        const auto background_result = state.host.fill_background(
            client, D2D1::ColorF(state.host.theme.background));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        const auto background =
            enabled
                ? (down ? style.pressed
                        : state.host.hover_color(style.surface, style.hover))
                : style.disabled;
        const auto border =
            enabled ? state.host.hover_color(style.border, style.focus)
                    : style.border;
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        auto brush_result =
            state.host.solid_brush(D2D1::ColorF(background), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.FillRoundedRectangle(bounds, brush.Get());
        brush.Reset();
        brush_result = state.host.solid_brush(D2D1::ColorF(border), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.DrawRoundedRectangle(bounds, brush.Get(), 1.0f);
        if (state.active() && client.right > 12 && client.bottom > 12) {
            const auto radius = (std::max)(0.0f, style.radius - 2.0f);
            const auto focus = D2D1::RoundedRect(
                D2D1::RectF(4.0f, 4.0f, static_cast<float>(client.right - 4),
                            static_cast<float>(client.bottom - 4)),
                radius, radius);
            brush.Reset();
            brush_result =
                state.host.solid_brush(D2D1::ColorF(style.focus), brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            target.DrawRoundedRectangle(focus, brush.Get(), 1.5f);
        }
        const auto inset = static_cast<float>(style.spacing);
        if (state.label.empty() || width <= 2 * inset || height <= 2 * inset) {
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
            state.text_format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            state.text_format_revision = state.host.theme_revision;
            state.text_format->SetParagraphAlignment(
                DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
        const auto label =
            D2D1::RectF(inset, inset, width - inset, height - inset);
        brush.Reset();
        const auto text_color =
            enabled ? D2D1::ColorF(state.host.theme.text)
                    : D2D1::ColorF(state.host.theme.disabled_text);
        brush_result = state.host.solid_brush(text_color, brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.DrawText(text.get(), static_cast<UINT32>(count),
                        state.text_format.Get(),
                        label, brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
