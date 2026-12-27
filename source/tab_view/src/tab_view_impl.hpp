// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_TAB_VIEW_IMPL_HPP_
#define VIEW_FERRY_TAB_VIEW_IMPL_HPP_

#include <string>
#include <vector>
#include <view_ferry/tab_view.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#endif

struct view_ferry::TabView::Impl {
    struct PageRequest;
    struct Page {
        Control* control = nullptr;
        std::string title;
#ifdef _WIN32
        std::wstring native_title;
        Microsoft::WRL::ComPtr<IDWriteTextLayout> title_layout;
#endif
    };

    explicit Impl(TabView& owner, control_detail::Backend& host) noexcept
        : owner(owner), host(host) {}

    TabView& owner;
    control_detail::Backend& host;
    std::vector<Page> pages;
    std::size_t current = TabView::NO_SELECTION;
    std::size_t pressed = TabView::NO_SELECTION;
    bool updating = false;
    bool layout_pending = false;

    struct Update {
        explicit Update(Impl& state) noexcept : state(state) {
            state.updating = true;
        }
        ~Update() noexcept {
            state.updating = false;
            if (state.layout_pending) {
                state.layout_pending = false;
                state.host.request_layout();
            }
        }
        Impl& state;
    };

    bool attached() const noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        return host.owner != nullptr;
#else
        return false;
#endif
    }
    Page* find(Control& page) noexcept;
    const Page* find(Control& page) const noexcept;
    int header_height() const noexcept;
    ErrorCode apply_page_geometry(Page& page) noexcept;
    ErrorCode apply_visibility() noexcept;
    ErrorCode attach_pending() noexcept;
    ErrorCode select_page(std::size_t index) noexcept;
    ErrorCode publish_state() noexcept;
    void refresh() noexcept;

#if defined(_WIN32) || defined(VIEW_FERRY_X11)
    void select_from_input(std::size_t index) noexcept;
    std::size_t header_at(ControlPosition position) const noexcept;
#endif
#ifdef _WIN32
    ErrorCode prepare_text_format() noexcept;
    ErrorCode prepare_title_layout(Page& page, float width,
                                   float height) noexcept;
    Microsoft::WRL::ComPtr<IDWriteFactory> write_factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format;
    std::uint64_t text_format_revision = 0;
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
#elif defined(VIEW_FERRY_X11)
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif
};

#endif  // VIEW_FERRY_TAB_VIEW_IMPL_HPP_
