// SPDX-License-Identifier: Apache-2.0

#include <dwrite.h>
#include <windows.h>

#include <climits>
#include <memory>
#include <new>

#include "../combo_box_impl.hpp"

namespace view_ferry {
    ErrorCode ComboBox::Impl::paint(Control& control,
                                    ID2D1HwndRenderTarget& target,
                                    const RECT& client) noexcept {
        auto& state = *static_cast<ComboBox&>(control).impl_;
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        const auto background_result =
            state.host.fill_background(client, D2D1::ColorF(D2D1::ColorF::White));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        if (width <= 2 || height <= 2) {
            return ErrorCode::SUCCESS;
        }

        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        auto brush_result = state.host.solid_brush(
            D2D1::ColorF(state.host.enabled ? 0xFFFFFF : 0xF0F1F3), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        const auto box = D2D1::RoundedRect(
            D2D1::RectF(1.0f, 1.0f, static_cast<float>(width - 1),
                        static_cast<float>(height - 1)),
            4.0f, 4.0f);
        target.FillRoundedRectangle(box, brush.Get());
        brush.Reset();
        brush_result = state.host.solid_brush(
            D2D1::ColorF(state.host.enabled ? 0xB8C2D0 : 0xD0D4DA), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.DrawRoundedRectangle(box, brush.Get(), 1.0f);
        const float center_x = static_cast<float>(width - 14);
        const float center_y = static_cast<float>(height) / 2.0f;
        target.DrawLine(D2D1::Point2F(center_x - 4.0f, center_y - 2.0f),
                        D2D1::Point2F(center_x, center_y + 2.0f), brush.Get(),
                        1.5f);
        target.DrawLine(D2D1::Point2F(center_x, center_y + 2.0f),
                        D2D1::Point2F(center_x + 4.0f, center_y - 2.0f),
                        brush.Get(), 1.5f);

        if (state.edit_text.empty() || width <= 22 || height <= 6) {
            return ErrorCode::SUCCESS;
        }
        if (state.edit_text.size() > INT_MAX) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const int length = static_cast<int>(state.edit_text.size());
        std::unique_ptr<wchar_t[]> text(
            new (std::nothrow) wchar_t[static_cast<std::size_t>(length) + 1]);
        if (!text) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const int count = MultiByteToWideChar(
            CP_UTF8, MB_ERR_INVALID_CHARS, state.edit_text.data(), length,
            text.get(), length);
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
            state.text_format->SetParagraphAlignment(
                DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
        brush.Reset();
        brush_result = state.host.solid_brush(
            D2D1::ColorF(state.host.enabled ? 0x1F2937 : 0x9AA1AA), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        const auto text_box = D2D1::RectF(
            7.0f, 1.0f, static_cast<float>(width - 22),
            static_cast<float>(height - 1));
        target.DrawText(text.get(), static_cast<UINT32>(count),
                        state.text_format.Get(),
                        text_box, brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
