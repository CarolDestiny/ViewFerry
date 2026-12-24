// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <climits>
#include <memory>
#include <new>

#include "../status_bar_impl.hpp"

namespace view_ferry {
    ErrorCode StatusBar::Impl::paint(Control& control,
                                     ID2D1HwndRenderTarget& target,
                                     const RECT& client) noexcept {
        auto& state = *static_cast<StatusBar&>(control).impl_;
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        const auto background_result = state.host.fill_background(
            client, D2D1::ColorF(state.host.theme.background));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        if (width <= 4 || height <= 4) return ErrorCode::SUCCESS;

        const int pad = state.host.theme.spacing;
        if (!state.value.empty() && width > 2 * pad && height > 8) {
            if (!state.write_factory) {
                const auto result = DWriteCreateFactory(
                    DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                    reinterpret_cast<IUnknown**>(
                        state.write_factory.GetAddressOf()));
                if (FAILED(result)) return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            if (state.text_format_revision != state.host.theme_revision) {
                state.text_format.Reset();
            }
            if (!state.text_format) {
                if (FAILED(state.write_factory->CreateTextFormat(
                        state.host.theme.font_family, nullptr,
                        DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                        DWRITE_FONT_STRETCH_NORMAL, state.host.theme.font_size,
                        L"", state.text_format.GetAddressOf()))) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                state.text_format_revision = state.host.theme_revision;
                state.text_format->SetParagraphAlignment(
                    DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            }
            if (state.value.size() > INT_MAX) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            const int length = static_cast<int>(state.value.size());
            std::unique_ptr<wchar_t[]> wide(new (std::nothrow) wchar_t[length]);
            if (!wide) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                                  state.value.data(), length,
                                                  wide.get(), length);
            if (!count) return ErrorCode::WINDOW_OPERATION_FAILED;
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
            auto brush_result = state.host.solid_brush(
                D2D1::ColorF(state.host.theme.muted), brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            target.DrawText(wide.get(), static_cast<UINT32>(count),
                            state.text_format.Get(),
                            D2D1::RectF(static_cast<float>(pad), 2.0f,
                                        static_cast<float>(width - pad),
                                        static_cast<float>(height - 6)),
                            brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
        if (state.progress_visible && height >= 5) {
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
            auto brush_result = state.host.solid_brush(
                D2D1::ColorF(state.host.theme.accent), brush);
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
