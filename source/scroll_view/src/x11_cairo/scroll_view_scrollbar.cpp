// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cstdint>

#include "../scroll_view_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    namespace {
        int clamped(std::int64_t value, int maximum) noexcept {
            return static_cast<int>(std::max<std::int64_t>(
                0, std::min<std::int64_t>(maximum, value)));
        }
    }  // namespace

    bool ScrollView::Impl::vertical_bar(VerticalBar& bar) const noexcept {
        const auto view = viewport();
        const int slot_width = host.size.width - view.width;
        if (!vertical_scrollbar || !content || extent.height <= view.height ||
            slot_width < 6 || view.height < 20) {
            return false;
        }
        bar.left = view.width;
        const int inset = slot_width / 4;
        bar.track_left = view.width + inset;
        bar.track_width = slot_width - 2 * inset;
        bar.track_top = 2;
        bar.track_height = view.height - 4;
        const auto proportional =
            static_cast<int>(static_cast<std::int64_t>(view.height) *
                             bar.track_height / extent.height);
        bar.thumb_length =
            std::min(bar.track_height - 1, std::max(18, proportional));
        bar.travel = bar.track_height - bar.thumb_length;
        bar.maximum = extent.height - view.height;
        bar.thumb_top =
            bar.track_top +
            static_cast<int>((static_cast<std::int64_t>(offset.y) * bar.travel +
                              bar.maximum / 2) /
                             bar.maximum);
        return true;
    }

    void ScrollView::Impl::repaint_bar() noexcept { host.repaint(); }

    void ScrollView::Impl::cancel_bar(bool release_capture) noexcept {
        if (thumb_grab < 0 && !thumb_hot) {
            return;
        }
        const bool dragging = thumb_grab >= 0;
        thumb_grab = -1;
        thumb_hot = false;
        if (dragging && release_capture) {
            (void)host.release_pointer();
        }
        repaint_bar();
    }

    ErrorCode ScrollView::Impl::paint(Control& control,
                                      cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        const auto& state = *static_cast<ScrollView&>(control).impl_;
        const auto& theme = state.host.theme;
        set_color(target, theme.background);
        cairo_paint(target);
        VerticalBar bar = {};
        if (!state.vertical_bar(bar)) {
            return cairo_result(cairo_status(target));
        }
        const auto fill = [&](int top, int height,
                              std::uint32_t color) noexcept {
            set_color(target, color);
            cairo_save(target);
            cairo_translate(target, bar.track_left, top);
            rounded_rect(target, 0, {bar.track_width, height}, theme.radius);
            cairo_fill(target);
            cairo_restore(target);
        };
        fill(bar.track_top, bar.track_height, theme.track);
        const auto thumb_color = !state.host.accepts_input()
                                     ? theme.disabled_text
                                 : state.thumb_grab >= 0 ? theme.accent
                                 : state.thumb_hot       ? theme.focus
                                                         : theme.muted;
        fill(bar.thumb_top, bar.thumb_length, thumb_color);
        return cairo_result(cairo_status(target));
    }

    void ScrollView::on_mouse_down(const MouseEvent& event) noexcept {
        auto& state = *impl_;
        Impl::VerticalBar bar = {};
        if (event.button != MouseButton::LEFT || state.updating ||
            !state.vertical_bar(bar) || !state.host.contains(event.position) ||
            event.position.x < bar.left) {
            return;
        }
        if (bar.contains_thumb(event.position.y)) {
            // The host already routes the press and its release to this
            // control. Leave the keyboard focus on the current descendant.
            state.host.pointer_pressed = true;
            state.thumb_grab = event.position.y - bar.thumb_top;
            state.repaint_bar();
            return;
        }
        const auto page = event.position.y < bar.thumb_top
                              ? -state.viewport().height
                              : state.viewport().height;
        const auto desired = static_cast<std::int64_t>(state.offset.y) + page;
        (void)state.set_offset({state.offset.x, clamped(desired, bar.maximum)});
    }

    void ScrollView::on_mouse_move(const MouseEvent& event) noexcept {
        auto& state = *impl_;
        Impl::VerticalBar bar = {};
        if (!state.vertical_bar(bar)) {
            state.cancel_bar(true);
            return;
        }
        if (state.thumb_grab >= 0) {
            if (!state.host.pointer_pressed) {
                state.cancel_bar(false);
                return;
            }
            const auto desired = static_cast<std::int64_t>(event.position.y) -
                                 state.thumb_grab - bar.track_top;
            const auto top = clamped(desired, bar.travel);
            const auto offset =
                static_cast<int>((static_cast<std::int64_t>(top) * bar.maximum +
                                  bar.travel / 2) /
                                 bar.travel);
            (void)state.set_offset({state.offset.x, offset});
            return;
        }
        const bool hot = state.host.contains(event.position) &&
                         event.position.x >= bar.left &&
                         bar.contains_thumb(event.position.y);
        if (hot != state.thumb_hot) {
            state.thumb_hot = hot;
            state.repaint_bar();
        }
    }

    void ScrollView::on_mouse_up(const MouseEvent& event) noexcept {
        if (event.button == MouseButton::LEFT && impl_->vertical_scrollbar) {
            impl_->cancel_bar(true);
            ScrollView::on_mouse_move(event);
        }
    }

    void ScrollView::on_mouse_leave() noexcept {
        if (impl_->thumb_hot) {
            impl_->thumb_hot = false;
            impl_->repaint_bar();
        }
    }

    void ScrollView::on_mouse_capture_lost() noexcept {
        impl_->cancel_bar(false);
    }

    void ScrollView::on_cancel_interaction() noexcept {
        impl_->cancel_bar(true);
    }
}  // namespace view_ferry
