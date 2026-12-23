// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_COMBO_BOX_IMPL_HPP_
#define VIEW_FERRY_COMBO_BOX_IMPL_HPP_

#include <string>
#include <vector>
#include <view_ferry/combo_box.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#endif

struct view_ferry::ComboBox::Impl {
    struct ItemsRequest;
    struct IndexRequest;
    struct EditableRequest;
    struct TextRequest;

    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    std::vector<std::string> values;
    std::size_t index = ComboBox::NO_SELECTION;
    std::string edit_text;
    bool editable = false;
    bool pressed = false;

    void refresh() noexcept;
    ErrorCode publish_state() noexcept;
    ErrorCode select_relative(long long delta) noexcept;
#ifdef _WIN32
    ErrorCode open_popup() noexcept;
#endif

#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
    Microsoft::WRL::ComPtr<IDWriteFactory> write_factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format;
#endif
};

#endif  // VIEW_FERRY_COMBO_BOX_IMPL_HPP_
