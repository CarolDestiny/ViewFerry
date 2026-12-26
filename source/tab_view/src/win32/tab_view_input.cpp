// SPDX-License-Identifier: Apache-2.0

#include "../tab_view_impl.hpp"

namespace view_ferry {
    std::size_t TabView::Impl::header_at(
        ControlPosition position) const noexcept {
        RECT bounds = {};
        if (pages.empty() || position.y >= header_height() ||
            !GetClientRect(host.window, &bounds) ||
            !PtInRect(&bounds, {position.x, position.y})) {
            return NO_SELECTION;
        }
        const auto width = static_cast<double>(bounds.right - bounds.left);
        const auto index =
            static_cast<std::size_t>(position.x / width * pages.size());
        return index < pages.size() ? index : NO_SELECTION;
    }

    void TabView::Impl::select_from_input(std::size_t index) noexcept {
        // select_page releases its update guard before reentrant user code.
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
            state.host.release_pointer();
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
        if (index >= state.pages.size()) {
            TabView::on_cancel_interaction();
            return;
        }
        Control* page = state.pages[index].control;
        state.pressed = NO_SELECTION;
        state.refresh();
        if (state.host.release_pointer() &&
            state.header_at(event.position) == index &&
            state.pages[index].control == page && state.host.accepts_input() &&
            GetFocus() == state.host.window) {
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
            impl_->host.release_pointer();
            impl_->refresh();
        }
    }

    void TabView::on_key_down(const KeyEvent& event) noexcept {
        auto& state = *impl_;
        const auto count = state.pages.size();
        if (!count || state.updating || event.control ||
            GetFocus() != state.host.window || !state.host.accepts_input()) {
            return;
        }
        auto index = state.current;
        switch (event.key) {
            case VK_HOME:
                index = 0;
                break;
            case VK_END:
                index = count - 1;
                break;
            case VK_LEFT:
                index =
                    index == NO_SELECTION || index == 0 ? count - 1 : index - 1;
                break;
            case VK_RIGHT:
                index = index >= count - 1 ? 0 : index + 1;
                break;
            default:
                return;
        }
        state.select_from_input(index);
    }
}  // namespace view_ferry
