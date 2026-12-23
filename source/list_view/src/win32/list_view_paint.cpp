// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <climits>
#include <memory>

#include "../list_view_impl.hpp"

namespace view_ferry {
    ErrorCode ListView::Impl::paint(Control& control,
                                    ID2D1HwndRenderTarget& target,
                                    const RECT& client) noexcept {
        auto& state = *static_cast<ListView&>(control).impl_;
        const auto background_result =
            state.host.fill_background(client, D2D1::ColorF(D2D1::ColorF::White));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 0 || height <= 0) return ErrorCode::SUCCESS;
        if (!state.write_factory) {
            const auto result = DWriteCreateFactory(
                DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown**>(state.write_factory.GetAddressOf()));
            if (FAILED(result)) return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        auto brush_result =
            state.host.solid_brush(D2D1::ColorF(0x1F2937), brush);
        if (brush_result != ErrorCode::SUCCESS) {
            return brush_result;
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
        std::vector<ModelItem> items;
        std::size_t selected = ListView::NO_SELECTION;
        {
            std::lock_guard<std::mutex> lock(state.mutex);
            try {
                items = state.items;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            selected = state.current;
        }
        const int row_height = 28;
        for (std::size_t index = 0; index < items.size(); ++index) {
            const int top = static_cast<int>(index) * row_height;
            if (top >= height) break;
            const auto color = index == selected ? D2D1::ColorF(0xDBEAFE)
                                                 : D2D1::ColorF(0xF8FAFC);
            brush.Reset();
            brush_result = state.host.solid_brush(color, brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            target.FillRectangle(D2D1::RectF(0.0f, static_cast<float>(top),
                                              static_cast<float>(width),
                                              static_cast<float>(top + row_height)),
                                 brush.Get());
            if (items[index].text.size() > INT_MAX) return ErrorCode::INVALID_ARGUMENT;
            std::unique_ptr<wchar_t[]> text(new (std::nothrow)
                wchar_t[items[index].text.size() + 1]);
            if (!text) return ErrorCode::OUT_OF_MEMORY;
            const int count = MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, items[index].text.data(),
                static_cast<int>(items[index].text.size()), text.get(),
                static_cast<int>(items[index].text.size()));
            if (!count && !items[index].text.empty()) return ErrorCode::WINDOW_OPERATION_FAILED;
            text[count] = L'\0';
            brush.Reset();
            brush_result = state.host.solid_brush(
                items[index].enabled ? D2D1::ColorF(0x1F2937)
                                     : D2D1::ColorF(0x9CA3AF),
                brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            target.DrawText(text.get(), static_cast<UINT32>(count),
                            state.text_format.Get(),
                            D2D1::RectF(8.0f, static_cast<float>(top + 2),
                                        static_cast<float>(width - 8),
                                        static_cast<float>(top + row_height - 2)),
                            brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
