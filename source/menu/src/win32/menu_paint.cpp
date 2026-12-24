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
        const auto background_result = state.host.fill_background(
            client, D2D1::ColorF(state.host.theme.surface));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 4 || height <= 0) return ErrorCode::SUCCESS;
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        auto brush_result = state.host.solid_brush(
            D2D1::ColorF(state.host.theme.border), brush);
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
            Microsoft::WRL::ComPtr<IDWriteInlineObject> ellipsis;
            const DWRITE_TRIMMING trimming = {
                DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            if (FAILED(state.text_format->SetWordWrapping(
                    DWRITE_WORD_WRAPPING_NO_WRAP)) ||
                FAILED(state.write_factory->CreateEllipsisTrimmingSign(
                    state.text_format.Get(), ellipsis.GetAddressOf())) ||
                FAILED(state.text_format->SetTrimming(&trimming,
                                                      ellipsis.Get()))) {
                state.text_format.Reset();
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            state.text_format_revision = state.host.theme_revision;
            state.text_format->SetParagraphAlignment(
                DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
        const int row_height = state.row_height();
        const auto inset = static_cast<float>(state.host.theme.spacing);
        int y = 0;
        std::size_t index = 0;
        const bool focused = GetFocus() == state.host.window;
        const bool interactive = state.host.accepts_input();
        for (const auto& item : state.values) {
            if (y >= height) break;
            if (item.kind == MenuItemKind::SEPARATOR) {
                if (width > 8) {
                    target.DrawLine(
                        D2D1::Point2F(4.0f,
                                      static_cast<float>(y + row_height / 2)),
                        D2D1::Point2F(static_cast<float>(width - 4),
                                      static_cast<float>(y + row_height / 2)),
                        brush.Get(), 1.0f);
                }
            } else {
                const auto row =
                    D2D1::RectF(2.0f, static_cast<float>(y + 2),
                                static_cast<float>(width - 2),
                                static_cast<float>(y + row_height - 2));
                const auto rounded = D2D1::RoundedRect(
                    row, state.host.theme.radius, state.host.theme.radius);
                if (interactive && item.enabled && focused &&
                    state.cursor == index) {
                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> active;
                    brush_result = state.host.solid_brush(
                        D2D1::ColorF(state.pressed == index
                                         ? state.host.theme.pressed
                                         : state.host.theme.hover),
                        active);
                    if (brush_result != ErrorCode::SUCCESS) {
                        return brush_result;
                    }
                    target.FillRoundedRectangle(rounded, active.Get());
                }
                target.DrawRoundedRectangle(rounded, brush.Get(), 1.0f);
                const float text_x = item.checked ? inset + 14.0f : inset;
                if (width - inset > text_x && !item.text.empty() &&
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
                        item.enabled && interactive
                            ? D2D1::ColorF(state.host.theme.text)
                            : D2D1::ColorF(state.host.theme.disabled_text),
                        text_brush);
                    if (brush_result != ErrorCode::SUCCESS) {
                        return brush_result;
                    }
                    if (item.checked) {
                        target.DrawLine(
                            D2D1::Point2F(inset, y + row_height / 2.0f),
                            D2D1::Point2F(inset + 3.0f,
                                          y + row_height / 2.0f + 3.0f),
                            text_brush.Get(), 1.5f);
                        target.DrawLine(
                            D2D1::Point2F(inset + 3.0f,
                                          y + row_height / 2.0f + 3.0f),
                            D2D1::Point2F(inset + 9.0f,
                                          y + row_height / 2.0f - 4.0f),
                            text_brush.Get(), 1.5f);
                    }
                    target.DrawText(
                        text.get(), static_cast<UINT32>(count),
                        state.text_format.Get(),
                        D2D1::RectF(text_x, static_cast<float>(y + 2),
                                    width - inset,
                                    static_cast<float>(y + row_height - 2)),
                        text_brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
                }
            }
            ++index;
            y += row_height;
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
