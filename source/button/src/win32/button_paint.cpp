// SPDX-License-Identifier: Apache-2.0

#include <dwrite.h>
#include <windows.h>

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
        const bool enabled = state.host.enabled;
        const bool down = state.press == Press::MOUSE
                              ? state.hovered
                              : state.press != Press::NONE;
        const auto bounds = D2D1::RoundedRect(
            D2D1::RectF(1.0f, 1.0f, static_cast<float>(client.right - 1),
                        static_cast<float>(client.bottom - 1)),
            6.0f, 6.0f);
        const auto background_result =
            state.host.fill_background(client, D2D1::ColorF(D2D1::ColorF::White));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        const auto background = enabled
                                    ? (down            ? D2D1::ColorF(0xD7E7FF)
                                       : state.hovered ? D2D1::ColorF(0xE8F1FF)
                                                       : D2D1::ColorF(0xF5F7FA))
                                    : D2D1::ColorF(0xF0F1F3);
        const auto border = enabled ? (state.hovered ? D2D1::ColorF(0x3978D3)
                                                     : D2D1::ColorF(0xB8C2D0))
                                    : D2D1::ColorF(0xD0D4DA);
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        auto brush_result = state.host.solid_brush(background, brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.FillRoundedRectangle(bounds, brush.Get());
        brush.Reset();
        brush_result = state.host.solid_brush(border, brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.DrawRoundedRectangle(bounds, brush.Get(), 1.0f);
        if (state.active() && client.right > 12 && client.bottom > 12) {
            const auto focus = D2D1::RoundedRect(
                D2D1::RectF(4.0f, 4.0f, static_cast<float>(client.right - 4),
                            static_cast<float>(client.bottom - 4)),
                4.0f, 4.0f);
            brush.Reset();
            brush_result = state.host.solid_brush(
                D2D1::ColorF(0x2B6CB0), brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            target.DrawRoundedRectangle(focus, brush.Get(), 1.5f);
        }
        if (state.label.empty() || client.right <= 12 || client.bottom <= 6) {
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
        if (!state.text_format) {
            if (FAILED(state.write_factory->CreateTextFormat(
                    L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                    14.0f, L"", state.text_format.GetAddressOf()))) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            state.text_format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            state.text_format->SetParagraphAlignment(
                DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
        const auto label = D2D1::RectF(
            7.0f + (down ? 1.0f : 0.0f), 4.0f + (down ? 1.0f : 0.0f),
            static_cast<float>(client.right - 7) + (down ? 1.0f : 0.0f),
            static_cast<float>(client.bottom - 4) + (down ? 1.0f : 0.0f));
        brush.Reset();
        const auto text_color =
            enabled ? D2D1::ColorF(0x1F2937) : D2D1::ColorF(0x9AA1AA);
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
