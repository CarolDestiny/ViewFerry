// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <memory>
#include <utility>

#include "../tab_view_impl.hpp"

namespace view_ferry {
    ErrorCode TabView::Impl::prepare_text_format() noexcept {
        if (text_format && text_format_revision == host.theme_revision) {
            return ErrorCode::SUCCESS;
        }
        if (!write_factory &&
            FAILED(DWriteCreateFactory(
                DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown**>(write_factory.GetAddressOf())))) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        Microsoft::WRL::ComPtr<IDWriteTextFormat> format;
        if (FAILED(write_factory->CreateTextFormat(
                host.theme.font_family, nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                host.theme.font_size, L"", format.GetAddressOf())) ||
            FAILED(format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER)) ||
            FAILED(format->SetParagraphAlignment(
                DWRITE_PARAGRAPH_ALIGNMENT_CENTER)) ||
            FAILED(format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP))) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        Microsoft::WRL::ComPtr<IDWriteInlineObject> ellipsis;
        const DWRITE_TRIMMING trimming = {DWRITE_TRIMMING_GRANULARITY_CHARACTER,
                                          0, 0};
        if (FAILED(write_factory->CreateEllipsisTrimmingSign(
                format.Get(), ellipsis.GetAddressOf())) ||
            FAILED(format->SetTrimming(&trimming, ellipsis.Get()))) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        for (auto& page : pages) {
            page.title_layout.Reset();
        }
        text_format = std::move(format);
        text_format_revision = host.theme_revision;
        return ErrorCode::SUCCESS;
    }

    ErrorCode TabView::Impl::prepare_title_layout(Page& page, float width,
                                                  float height) noexcept {
        const auto prepared = prepare_text_format();
        if (prepared != ErrorCode::SUCCESS) {
            return prepared;
        }
        if (!page.title_layout) {
            const auto created = write_factory->CreateTextLayout(
                page.native_title.data(),
                static_cast<UINT32>(page.native_title.size()),
                text_format.Get(), width, height,
                page.title_layout.GetAddressOf());
            return SUCCEEDED(created) ? ErrorCode::SUCCESS
                                      : ErrorCode::WINDOW_OPERATION_FAILED;
        }
        if ((page.title_layout->GetMaxWidth() != width &&
             FAILED(page.title_layout->SetMaxWidth(width))) ||
            (page.title_layout->GetMaxHeight() != height &&
             FAILED(page.title_layout->SetMaxHeight(height)))) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode TabView::Impl::paint(Control& control,
                                   ID2D1HwndRenderTarget& target,
                                   const RECT& client) noexcept {
        using Microsoft::WRL::ComPtr;
        auto& state = *static_cast<TabView&>(control).impl_;
        auto result = state.host.fill_background(
            client, D2D1::ColorF(state.host.theme.background));
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        const auto width = static_cast<float>(client.right - client.left);
        const auto height = static_cast<float>(
            (std::min)(state.header_height(),
                       static_cast<int>(client.bottom - client.top)));
        if (width <= 0.0f || height <= 0.0f) {
            return ErrorCode::SUCCESS;
        }
        result = state.host.fill_background(
            {0, 0, client.right - client.left, static_cast<LONG>(height)},
            D2D1::ColorF(state.host.theme.surface));
        if (result != ErrorCode::SUCCESS || state.pages.empty()) {
            return result;
        }
        const bool enabled = state.host.accepts_input();
        const bool focused = enabled && GetFocus() == state.host.window;
        ComPtr<ID2D1SolidColorBrush> accent;
        ComPtr<ID2D1SolidColorBrush> text;
        ComPtr<ID2D1SolidColorBrush> active;
        for (const auto& color :
             {std::make_pair(enabled ? state.host.theme.accent
                                     : state.host.theme.disabled_text,
                             std::addressof(accent)),
              std::make_pair(enabled ? state.host.theme.text
                                     : state.host.theme.disabled_text,
                             std::addressof(text)),
              std::make_pair(state.host.theme.selection,
                             std::addressof(active))}) {
            result = state.host.solid_brush(D2D1::ColorF(color.first),
                                            *color.second);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
        }

        const auto padding = static_cast<float>(state.host.theme.spacing);
        const auto tab_width = width / static_cast<float>(state.pages.size());
        for (std::size_t index = 0; index < state.pages.size(); ++index) {
            const auto left = tab_width * index;
            const auto right = tab_width * (index + 1);
            const auto bottom = (std::max)(0.0f, height - 3.0f);
            const bool selected = index == state.current;
            if (index == state.pressed || (selected && focused)) {
                target.FillRectangle(D2D1::RectF(left, 0, right, height),
                                     active.Get());
            }
            if (selected) {
                target.FillRectangle(D2D1::RectF(left, bottom, right, height),
                                     accent.Get());
            }
            auto& page = state.pages[index];
            if (!page.native_title.empty() && tab_width > 2 * padding &&
                bottom > 0) {
                result = state.prepare_title_layout(
                    page, tab_width - 2 * padding, bottom);
                if (result != ErrorCode::SUCCESS) {
                    return result;
                }
                target.DrawTextLayout(D2D1::Point2F(left + padding, 0.0f),
                                      page.title_layout.Get(), text.Get(),
                                      D2D1_DRAW_TEXT_OPTIONS_CLIP);
            }
        }
        if (focused && state.current == NO_SELECTION) {
            target.DrawRectangle(
                D2D1::RectF(0.5f, 0.5f, width - 0.5f, height - 0.5f),
                accent.Get());
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
