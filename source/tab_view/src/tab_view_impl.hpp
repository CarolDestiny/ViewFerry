// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_TAB_VIEW_IMPL_HPP_
#define VIEW_FERRY_TAB_VIEW_IMPL_HPP_

#include <string>
#include <vector>

#include <view_ferry/tab_view.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <d2d1.h>
#include <wrl/client.h>
#endif

struct view_ferry::TabView::Impl {
    struct PageRequest;

    struct Page {
        Control* control = nullptr;
        std::string title;
    };

    explicit Impl(TabView& owner, control_detail::Backend& host) noexcept
        : owner(owner), host(host) {}

    TabView& owner;
    control_detail::Backend& host;
    std::vector<Page> pages;
    std::size_t current = TabView::NO_SELECTION;

    bool attached() const noexcept {
#ifdef _WIN32
        return host.owner != nullptr;
#else
        return false;
#endif
    }
    Page* find(Control& page) noexcept;
    const Page* find(Control& page) const noexcept;
    ErrorCode apply_page_geometry(Page& page) noexcept;
    ErrorCode apply_visibility() noexcept;
    ErrorCode attach_pending() noexcept;
    ErrorCode publish_state() noexcept;
    void refresh() noexcept;

#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
#endif
};

#endif  // VIEW_FERRY_TAB_VIEW_IMPL_HPP_
