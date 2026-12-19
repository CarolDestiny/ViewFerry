// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_TEXT_EDIT_IMPL_HPP_
#define VIEW_FERRY_TEXT_EDIT_IMPL_HPP_

#include <view_ferry/text_edit.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <dwrite.h>
#endif

struct view_ferry::TextEdit::Impl {
    struct TextRequest;
    struct SelectionRequest;
    struct ClipboardRequest;
    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    std::string value;
    std::string composition;
    bool composition_active = false;
    std::size_t selection_start = 0;
    std::size_t selection_end = 0;
    std::size_t selection_anchor = 0;
    bool selection_extending = false;
    bool selection_reversed = false;
    void refresh() noexcept;
#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
    Microsoft::WRL::ComPtr<IDWriteFactory> write_factory;
#endif
};

#endif  // VIEW_FERRY_TEXT_EDIT_IMPL_HPP_
