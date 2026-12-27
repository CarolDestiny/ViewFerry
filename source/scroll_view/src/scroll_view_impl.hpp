// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_SCROLL_VIEW_IMPL_HPP_
#define VIEW_FERRY_SCROLL_VIEW_IMPL_HPP_

#include <view_ferry/scroll_view.hpp>

#include "control_backend.hpp"

struct view_ferry::ScrollView::Impl {
    struct ContentRequest;
    struct ContentSizeRequest;
    struct OffsetRequest;
    struct ViewportRequest;
    struct ScrollbarRequest;
    struct Update;

    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    Control* content = nullptr;
    ControlSize extent = {0, 0};
    ControlPosition offset = {0, 0};
    bool auto_size = false;
    bool vertical_scrollbar = false;
    bool updating = false;
    bool layout_pending = false;
#ifdef _WIN32
    struct VerticalBar {
        RECT slot;
        RECT track;
        int thumb_top;
        int thumb_length;
        int travel;
        int maximum;
    };

    int wheel_remainder = 0;
    int thumb_grab = -1;
    bool thumb_hot = false;
    bool content_clipped = false;
    RECT content_clip = {};

    bool vertical_bar(VerticalBar& bar) const noexcept;
    void repaint_bar() noexcept;
    void cancel_bar(bool release_capture) noexcept;
    ErrorCode clip_content(HWND child, ControlSize size,
                           ControlPosition start) noexcept;
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
#elif defined(VIEW_FERRY_X11)
    struct VerticalBar {
        int left;
        int track_left;
        int track_width;
        int track_top;
        int track_height;
        int thumb_top;
        int thumb_length;
        int travel;
        int maximum;

        bool contains_thumb(int y) const noexcept {
            return y >= thumb_top && y < thumb_top + thumb_length;
        }
    };

    int wheel_remainder = 0;
    int thumb_grab = -1;
    bool thumb_hot = false;

    bool vertical_bar(VerticalBar& bar) const noexcept;
    void repaint_bar() noexcept;
    void cancel_bar(bool release_capture) noexcept;
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif

    ControlSize viewport() const noexcept;
    bool attached() const noexcept;
    ControlPosition limit(ControlPosition value,
                          const ControlSize& bounds) const noexcept;
    ErrorCode apply_geometry(ControlSize bounds, ControlPosition next) noexcept;
    ErrorCode resolve_extent(bool automatic, ControlSize& result) noexcept;
    ErrorCode relayout(bool publish) noexcept;
    ErrorCode set_offset(ControlPosition value) noexcept;
    ControlPosition clamp(ControlPosition value) const noexcept {
        return limit(value, extent);
    }
    ErrorCode publish_state() noexcept;
};

#endif  // VIEW_FERRY_SCROLL_VIEW_IMPL_HPP_
