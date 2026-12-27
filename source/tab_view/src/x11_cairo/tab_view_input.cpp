// SPDX-License-Identifier: Apache-2.0

#include <X11/keysym.h>

#include "../tab_view_impl.hpp"

namespace view_ferry {
    std::size_t TabView::Impl::header_at(
        ControlPosition position) const noexcept {
        if (pages.empty() || position.y >= header_height() ||
            !host.contains(position)) {
            return NO_SELECTION;
        }
        return static_cast<std::size_t>(static_cast<double>(position.x) /
                                        host.size.width * pages.size());
    }

    void TabView::Impl::select_from_input(std::size_t index) noexcept {
        if (index != current && select_page(index) == ErrorCode::SUCCESS) {
            owner.on_selection_edited(index);
        }
    }

    void TabView::on_mouse_down(const MouseEvent& event) noexcept {
        auto& state = *impl_;
        if (event.button != MouseButton::LEFT || state.updating ||
            state.pressed != NO_SELECTION) {
            return;
        }
        const auto index = state.header_at(event.position);
        if (index == NO_SELECTION) {
            return;
        }
        state.pressed = index;
        if (!state.host.begin_press() || state.pressed != index) {
            TabView::on_cancel_interaction();
            (void)state.host.release_pointer();
            return;
        }
        state.refresh();
    }

    void TabView::on_mouse_up(const MouseEvent& event) noexcept {
        auto& state = *impl_;
        if (event.button != MouseButton::LEFT ||
            state.pressed == NO_SELECTION) {
            return;
        }
        const auto index = state.pressed;
        state.pressed = NO_SELECTION;
        state.refresh();
        if (state.host.release_pointer() && state.host.accepts_input() &&
            state.host.owner->focused(state.host) &&
            state.header_at(event.position) == index) {
            state.select_from_input(index);
        }
    }

    void TabView::on_mouse_capture_lost() noexcept {
        impl_->pressed = NO_SELECTION;
        impl_->refresh();
    }

    void TabView::on_cancel_interaction() noexcept {
        if (impl_->pressed != NO_SELECTION) {
            impl_->pressed = NO_SELECTION;
            (void)impl_->host.release_pointer();
            impl_->refresh();
        }
    }

    void TabView::on_key_down(const KeyEvent& event) noexcept {
        auto& state = *impl_;
        const auto count = state.pages.size();
        if (!count || state.updating || event.control ||
            !state.host.accepts_input() ||
            !state.host.owner->focused(state.host)) {
            return;
        }
        auto index = state.current;
        switch (event.key) {
            case XK_Home:
                index = 0;
                break;
            case XK_End:
                index = count - 1;
                break;
            case XK_Left:
                index =
                    index == NO_SELECTION || index == 0 ? count - 1 : index - 1;
                break;
            case XK_Right:
                index = index >= count - 1 ? 0 : index + 1;
                break;
            default:
                return;
        }
        state.select_from_input(index);
    }
}  // namespace view_ferry
