// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_MENU_IMPL_HPP_
#define VIEW_FERRY_MENU_IMPL_HPP_

#include <vector>
#include <view_ferry/menu.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#endif

struct view_ferry::Menu::Impl {
    struct ItemsRequest;
    struct StateRequest;
    struct ActivateRequest;

    explicit Impl(Menu& owner, control_detail::Backend& host) noexcept
        : owner(owner), host(host) {}

    Menu& owner;
    control_detail::Backend& host;
    std::vector<MenuItem> values;

    MenuItem* find(const std::string& id) noexcept;
    const MenuItem* find(const std::string& id) const noexcept;
    ErrorCode publish_state() noexcept;
    void refresh() noexcept;

#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
    Microsoft::WRL::ComPtr<IDWriteFactory> write_factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format;
#endif
};

#endif  // VIEW_FERRY_MENU_IMPL_HPP_
