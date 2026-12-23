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
        target.Clear(D2D1::ColorF(D2D1::ColorF::White));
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
        if (FAILED(target.CreateSolidColorBrush(border, brush.GetAddressOf()))) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        target.DrawEllipse(circle, brush.Get(), 2.0f);
        if (state.checked) {
            brush.Reset();
            if (FAILED(target.CreateSolidColorBrush(D2D1::ColorF(0x2563EB),
                                                    brush.GetAddressOf()))) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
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
        Microsoft::WRL::ComPtr<IDWriteTextFormat> format;
        if (FAILED(state.write_factory->CreateTextFormat(
                L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 14.0f,
                L"", format.GetAddressOf()))) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> text_brush;
        if (FAILED(target.CreateSolidColorBrush(
                state.host.enabled ? D2D1::ColorF(0x1F2937)
                                   : D2D1::ColorF(0x9AA1AA),
                text_brush.GetAddressOf()))) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        const auto bounds = D2D1::RectF(24.0f, 1.0f,
                                        static_cast<float>(width - 2),
                                        static_cast<float>(height - 1));
        target.DrawText(text.get(), static_cast<UINT32>(count), format.Get(),
                        bounds, text_brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
