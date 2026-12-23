// SPDX-License-Identifier: Apache-2.0

#include <dwrite.h>
#include <windows.h>

#include <climits>
#include <memory>
#include <new>

#include "../label_impl.hpp"

namespace view_ferry {
    ErrorCode Label::Impl::paint(Control& control,
                                 ID2D1HwndRenderTarget& target,
                                 const RECT& client) noexcept {
        auto& state = *static_cast<Label&>(control).impl_;
        const auto background_result =
            state.host.fill_background(client, D2D1::ColorF(D2D1::ColorF::White));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        if (state.value.empty() || client.right <= 4 || client.bottom <= 4) {
            return ErrorCode::SUCCESS;
        }
        if (state.value.size() > INT_MAX) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const int length = static_cast<int>(state.value.size());
        std::unique_ptr<wchar_t[]> text(
            new (std::nothrow) wchar_t[static_cast<std::size_t>(length) + 1]);
        if (!text) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                              state.value.data(), length,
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
            state.text_format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            state.text_format->SetParagraphAlignment(
                DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        const auto brush_result =
            state.host.solid_brush(D2D1::ColorF(0x1F2937), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
        const auto bounds = D2D1::RectF(6.0f, 2.0f,
                                        static_cast<float>(client.right - 6),
                                        static_cast<float>(client.bottom - 2));
        target.DrawText(text.get(), static_cast<UINT32>(count),
                        state.text_format.Get(),
                        bounds, brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
