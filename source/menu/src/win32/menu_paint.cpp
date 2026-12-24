// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <climits>
#include <memory>
#include <new>

#include "../menu_impl.hpp"

namespace view_ferry {
    ErrorCode Menu::Impl::paint(Control& control, ID2D1HwndRenderTarget& target,
                                const RECT& client) noexcept {
        auto& state = *static_cast<Menu&>(control).impl_;
        const auto background_result =
            state.host.fill_background(client, D2D1::ColorF(0xF8FAFC));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 4 || height <= 0) return ErrorCode::SUCCESS;
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        auto brush_result =
            state.host.solid_brush(D2D1::ColorF(0xE2E8F0), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
        }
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
        int y = 0;
        std::size_t index = 0;
        const bool focused = GetFocus() == state.host.window;
        const bool interactive = state.host.accepts_input();
        for (const auto& item : state.values) {
            if (y >= height) break;
            if (item.kind == MenuItemKind::SEPARATOR) {
                if (width > 8) {
                    target.DrawLine(
                        D2D1::Point2F(4.0f, static_cast<float>(y + 15)),
                        D2D1::Point2F(static_cast<float>(width - 4),
                                      static_cast<float>(y + 15)),
                        brush.Get(), 1.0f);
                }
            } else {
                const auto row = D2D1::RectF(2.0f, static_cast<float>(y + 2),
                                             static_cast<float>(width - 2),
                                             static_cast<float>(y + 28));
                const auto rounded = D2D1::RoundedRect(row, 3.0f, 3.0f);
                if (interactive && item.enabled && focused &&
                    state.cursor == index) {
                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> active;
                    brush_result = state.host.solid_brush(
                        D2D1::ColorF(state.pressed == index ? 0xDBEAFE
                                                            : 0xEFF6FF),
                        active);
                    if (brush_result != ErrorCode::SUCCESS) {
                        return brush_result;
                    }
                    target.FillRoundedRectangle(rounded, active.Get());
                }
                target.DrawRoundedRectangle(rounded, brush.Get(), 1.0f);
                const float inset = item.checked ? 24.0f : 10.0f;
                if (width - 10 > inset && !item.text.empty() &&
                    item.text.size() <= INT_MAX) {
                    std::unique_ptr<wchar_t[]> text(
                        new (std::nothrow) wchar_t[item.text.size() + 1]);
                    if (!text) return ErrorCode::OUT_OF_MEMORY;
                    const int count = MultiByteToWideChar(
                        CP_UTF8, MB_ERR_INVALID_CHARS, item.text.data(),
                        static_cast<int>(item.text.size()), text.get(),
                        static_cast<int>(item.text.size()));
                    if (!count) return ErrorCode::WINDOW_OPERATION_FAILED;
                    text[count] = L'\0';
                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> text_brush;
                    brush_result = state.host.solid_brush(
                        item.enabled && interactive ? D2D1::ColorF(0x1F2937)
                                                    : D2D1::ColorF(0x9CA3AF),
                        text_brush);
                    if (brush_result != ErrorCode::SUCCESS) {
                        return brush_result;
                    }
                    if (item.checked) {
                        target.DrawLine(D2D1::Point2F(10.0f, y + 15.0f),
                                        D2D1::Point2F(13.0f, y + 18.0f),
                                        text_brush.Get(), 1.5f);
                        target.DrawLine(D2D1::Point2F(13.0f, y + 18.0f),
                                        D2D1::Point2F(19.0f, y + 11.0f),
                                        text_brush.Get(), 1.5f);
                    }
                    target.DrawText(
                        text.get(), static_cast<UINT32>(count),
                        state.text_format.Get(),
                        D2D1::RectF(inset, static_cast<float>(y + 2),
                                    static_cast<float>(width - 10),
                                    static_cast<float>(y + 28)),
                        text_brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
                }
            }
            ++index;
            y += ROW_HEIGHT;
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
