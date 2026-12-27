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
    enum class Press { NONE, POINTER, SPACE, ENTER };

    int row_height() const noexcept {
        const int height =
            static_cast<int>(host.theme.font_size * 1.5f) + host.theme.spacing;
        return height < 30 ? 30 : height;
    }
    static constexpr std::size_t NO_ITEM = static_cast<std::size_t>(-1);

    explicit Impl(Menu& owner, control_detail::Backend& host) noexcept
        : owner(owner), host(host) {}

    Menu& owner;
    control_detail::Backend& host;
    std::vector<MenuItem> values;
    std::size_t cursor = NO_ITEM;
    std::size_t pressed = NO_ITEM;
    Press press = Press::NONE;

    MenuItem* find(const std::string& id) noexcept;
    const MenuItem* find(const std::string& id) const noexcept;
    ErrorCode publish_state() noexcept;
    ErrorCode fire(const MenuItem& item, MenuActionSource source) noexcept;
    bool can_activate(std::size_t index) const noexcept;
    void refresh() noexcept;

#if defined(_WIN32) || defined(VIEW_FERRY_X11)
    std::size_t row_at(ControlPosition position) const noexcept;
    void move_cursor(bool reverse, bool from_edge) noexcept;
    static Press activate_key(unsigned key) noexcept;
    bool focused() const noexcept {
#ifdef _WIN32
        return GetFocus() == host.window;
#else
        return host.owner && host.owner->focused(host);
#endif
    }
#endif
#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
    Microsoft::WRL::ComPtr<IDWriteFactory> write_factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format;
    std::uint64_t text_format_revision = 0;
#elif defined(VIEW_FERRY_X11)
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif
};

#endif  // VIEW_FERRY_MENU_IMPL_HPP_
