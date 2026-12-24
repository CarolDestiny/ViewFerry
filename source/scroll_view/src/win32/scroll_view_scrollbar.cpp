// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cstdint>

#include "../scroll_view_impl.hpp"

namespace view_ferry {
    bool ScrollView::Impl::vertical_bar(VerticalBar& bar) const noexcept {
        const auto view = viewport();
        const int slot_width = host.size.width - view.width;
        if (!vertical_scrollbar || !content || extent.height <= view.height ||
            slot_width < 6 || view.height < 20) {
            return false;
        }
        bar.slot = {view.width, 0, host.size.width, view.height};
        const int inset = slot_width / 4;
        bar.track = {bar.slot.left + inset, 2, bar.slot.right - inset,
                     view.height - 2};
        const int track_length = bar.track.bottom - bar.track.top;
        const int min_thumb = std::min(18, track_length - 1);
        const auto proportional =
            static_cast<int>(static_cast<std::int64_t>(view.height) *
                             track_length / extent.height);
        bar.thumb_length =
            std::min(track_length - 1, std::max(min_thumb, proportional));
        bar.travel = track_length - bar.thumb_length;
        bar.maximum = extent.height - view.height;
        bar.thumb_top =
            bar.track.top +
            static_cast<int>((static_cast<std::int64_t>(offset.y) * bar.travel +
                              bar.maximum / 2) /
                             bar.maximum);
        return true;
    }

    void ScrollView::Impl::repaint_bar() noexcept {
        if (vertical_scrollbar && attached()) {
            const auto view = viewport();
            const RECT slot = {view.width, 0, host.size.width, view.height};
            InvalidateRect(host.window, &slot, FALSE);
        }
    }

    void ScrollView::Impl::cancel_bar(bool release_capture) noexcept {
        const bool dragging = thumb_grab >= 0;
        if (!dragging && !thumb_hot) {
            return;
        }
        thumb_grab = -1;
        thumb_hot = false;
        if (dragging && release_capture) {
            (void)host.release_pointer();
        }
        repaint_bar();
    }

    ErrorCode ScrollView::Impl::clip_content(HWND child, ControlSize size,
                                             ControlPosition start) noexcept {
        const int width = viewport().width;
        // The child HWND must leave the strip visible even if an explicitly
        // wide content control also scrolls horizontally.
        if (!vertical_scrollbar || size.width - start.x <= width) {
            if (content_clipped && !SetWindowRgn(child, nullptr, TRUE)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            content_clipped = false;
            return ErrorCode::SUCCESS;
        }
        const RECT clip = {start.x, 0, start.x + width, size.height};
        if (content_clipped && EqualRect(&content_clip, &clip)) {
            return ErrorCode::SUCCESS;
        }
        const HRGN region =
            CreateRectRgn(clip.left, clip.top, clip.right, clip.bottom);
        if (!region) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        if (!SetWindowRgn(child, region, TRUE)) {
            DeleteObject(region);
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        // The child HWND owns the region after SetWindowRgn succeeds.
        content_clip = clip;
        content_clipped = true;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ScrollView::Impl::paint(Control& control,
                                      ID2D1HwndRenderTarget& target,
                                      const RECT&) noexcept {
        using Microsoft::WRL::ComPtr;
        auto& state = *static_cast<ScrollView&>(control).impl_;
        VerticalBar bar = {};
        if (!state.vertical_bar(bar)) {
            return ErrorCode::SUCCESS;
        }
        const auto& theme = state.host.theme;
        ComPtr<ID2D1SolidColorBrush> track;
        auto status = state.host.solid_brush(D2D1::ColorF(theme.track), track);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        const auto thumb_color = !state.host.accepts_input()
                                     ? theme.disabled_text
                                 : state.thumb_grab >= 0 ? theme.accent
                                 : state.thumb_hot       ? theme.focus
                                                         : theme.muted;
        ComPtr<ID2D1SolidColorBrush> thumb;
        status = state.host.solid_brush(D2D1::ColorF(thumb_color), thumb);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        const auto radius =
            std::min(theme.radius,
                     static_cast<float>(bar.track.right - bar.track.left) / 2);
        const auto shape = [&](int top, int bottom) noexcept {
            return D2D1::RoundedRect(
                D2D1::RectF(static_cast<float>(bar.track.left),
                            static_cast<float>(top),
                            static_cast<float>(bar.track.right),
                            static_cast<float>(bottom)),
                radius, radius);
        };
        target.FillRoundedRectangle(shape(bar.track.top, bar.track.bottom),
                                    track.Get());
        target.FillRoundedRectangle(
            shape(bar.thumb_top, bar.thumb_top + bar.thumb_length),
            thumb.Get());
        return ErrorCode::SUCCESS;
    }

    void ScrollView::on_mouse_down(const MouseEvent& event) noexcept {
        auto& state = *impl_;
        Impl::VerticalBar bar = {};
        if (event.button != MouseButton::LEFT || state.updating ||
            !state.vertical_bar(bar) ||
            !PtInRect(&bar.slot, {event.position.x, event.position.y})) {
            return;
        }
        if (event.position.y >= bar.thumb_top &&
            event.position.y < bar.thumb_top + bar.thumb_length) {
            SetCapture(state.host.window);
            if (GetCapture() == state.host.window) {
                if (!state.host.accepts_input() || !state.vertical_bar(bar) ||
                    event.position.y < bar.thumb_top ||
                    event.position.y >= bar.thumb_top + bar.thumb_length) {
                    (void)state.host.release_pointer();
                    return;
                }
                state.thumb_grab = event.position.y - bar.thumb_top;
                state.repaint_bar();
            }
            return;
        }
        const auto page = event.position.y < bar.thumb_top
                              ? -state.viewport().height
                              : state.viewport().height;
        const auto desired = static_cast<std::int64_t>(state.offset.y) + page;
        const auto offset = static_cast<int>(std::max<std::int64_t>(
            0, std::min<std::int64_t>(bar.maximum, desired)));
        control_detail::Host::LayoutScope scope(*state.host.owner);
        (void)state.set_offset({state.offset.x, offset});
    }

    void ScrollView::on_mouse_move(const MouseEvent& event) noexcept {
        auto& state = *impl_;
        Impl::VerticalBar bar = {};
        if (!state.vertical_bar(bar)) {
            state.cancel_bar(true);
            return;
        }
        if (state.thumb_grab >= 0) {
            if (GetCapture() != state.host.window) {
                state.cancel_bar(false);
                return;
            }
            const auto desired = static_cast<std::int64_t>(event.position.y) -
                                 state.thumb_grab - bar.track.top;
            const auto top = std::max<std::int64_t>(
                0, std::min<std::int64_t>(bar.travel, desired));
            const auto offset = static_cast<int>(
                (top * bar.maximum + bar.travel / 2) / bar.travel);
            control_detail::Host::LayoutScope scope(*state.host.owner);
            (void)state.set_offset({state.offset.x, offset});
            return;
        }
        const bool hot =
            PtInRect(&bar.slot, {event.position.x, event.position.y}) &&
            event.position.y >= bar.thumb_top &&
            event.position.y < bar.thumb_top + bar.thumb_length;
        if (hot != state.thumb_hot) {
            state.thumb_hot = hot;
            state.repaint_bar();
        }
    }

    void ScrollView::on_mouse_up(const MouseEvent& event) noexcept {
        auto& state = *impl_;
        if (state.vertical_scrollbar && event.button == MouseButton::LEFT) {
            state.cancel_bar(true);
            ScrollView::on_mouse_move(event);
        }
    }

    void ScrollView::on_mouse_leave() noexcept {
        auto& state = *impl_;
        if (state.thumb_hot) {
            state.thumb_hot = false;
            state.repaint_bar();
        }
    }

    void ScrollView::on_mouse_capture_lost() noexcept {
        impl_->cancel_bar(false);
    }

    void ScrollView::on_cancel_interaction() noexcept {
        impl_->cancel_bar(true);
    }
}  // namespace view_ferry
