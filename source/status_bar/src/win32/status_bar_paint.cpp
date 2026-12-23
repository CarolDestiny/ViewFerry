// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include "../status_bar_impl.hpp"

namespace view_ferry {
    ErrorCode StatusBar::Impl::paint(Control& control,
                                     ID2D1HwndRenderTarget& target,
                                     const RECT& client) noexcept {
        auto& state = *static_cast<StatusBar&>(control).impl_;
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        const auto background_result =
            state.host.fill_background(client, D2D1::ColorF(D2D1::ColorF::White));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        if (width <= 4 || height <= 4) return ErrorCode::SUCCESS;

        if (!state.value.empty()) {
            if (!state.write_factory) {
                const auto result = DWriteCreateFactory(
                    DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                    reinterpret_cast<IUnknown**>(
                        state.write_factory.GetAddressOf()));
                if (FAILED(result)) return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            if (!state.text_format) {
                if (FAILED(state.write_factory->CreateTextFormat(
                        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                        12.0f, L"", state.text_format.GetAddressOf()))) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                state.text_format->SetParagraphAlignment(
                    DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            }
            const int length = static_cast<int>(state.value.size());
            std::wstring wide(static_cast<std::size_t>(length) + 1, L'\0');
            const int count = MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, state.value.data(), length,
                &wide[0], length);
            if (!count) return ErrorCode::WINDOW_OPERATION_FAILED;
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
            auto brush_result = state.host.solid_brush(
                D2D1::ColorF(0x374151), brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            target.DrawText(wide.data(), static_cast<UINT32>(count),
                            state.text_format.Get(), D2D1::RectF(8.0f, 2.0f,
                            static_cast<float>(width - 8),
                            static_cast<float>(height - 2)), brush.Get(),
                            D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
        if (state.progress_visible && height >= 5) {
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
            auto brush_result = state.host.solid_brush(
                D2D1::ColorF(0x3B82F6), brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            const float progress = static_cast<float>(state.progress_value) / 100.0f;
            const float y = static_cast<float>(height - 3);
            target.DrawLine(D2D1::Point2F(0.0f, y),
                            D2D1::Point2F(static_cast<float>(width) * progress,
                                          y), brush.Get(), 2.0f);
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
