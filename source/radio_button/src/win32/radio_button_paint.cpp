// SPDX-License-Identifier: Apache-2.0

#include <dwrite.h>
#include <windows.h>

#include <climits>
#include <memory>
#include <new>

#include "../radio_button_impl.hpp"

namespace view_ferry {
    ErrorCode RadioButton::Impl::paint(Control& control,
                                    ID2D1HwndRenderTarget& target,
                                    const RECT& client) noexcept {
        auto& state = *static_cast<RadioButton&>(control).impl_;
        const auto background_result =
            state.host.fill_background(client, D2D1::ColorF(D2D1::ColorF::White));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 0 || height <= 4) {
            return ErrorCode::SUCCESS;
        }
        const float diameter = static_cast<float>(height < 20 ? height - 4 : 16);
        const float top = (static_cast<float>(height) - diameter) / 2.0f;
        const auto circle = D2D1::Ellipse(
            D2D1::Point2F(2.0f + diameter / 2.0f, top + diameter / 2.0f),
            diameter / 2.0f, diameter / 2.0f);
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        const auto border = state.host.enabled ? D2D1::ColorF(0x64748B)
                                               : D2D1::ColorF(0xCBD5E1);
        auto brush_result = state.host.solid_brush(border, brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        target.DrawEllipse(circle, brush.Get(), 2.0f);
        if (state.checked) {
            brush.Reset();
            brush_result = state.host.solid_brush(
                D2D1::ColorF(0x2563EB), brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            const float inner = diameter / 4.0f;
            target.FillEllipse(D2D1::Ellipse(circle.point, inner, inner),
                               brush.Get());
        }
        if (state.label.empty() || width <= 25) {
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
        const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                              state.label.data(), length,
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
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> text_brush;
        brush_result = state.host.solid_brush(
            state.host.enabled ? D2D1::ColorF(0x1F2937)
                               : D2D1::ColorF(0x9AA1AA),
            text_brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        const auto bounds = D2D1::RectF(24.0f, 1.0f,
                                        static_cast<float>(width - 2),
                                        static_cast<float>(height - 1));
        target.DrawText(text.get(), static_cast<UINT32>(count),
                        state.text_format.Get(),
                        bounds, text_brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
