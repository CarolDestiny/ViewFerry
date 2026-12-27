// SPDX-License-Identifier: Apache-2.0

#include <X11/keysym.h>

#include <algorithm>

#include "../list_view_impl.hpp"

namespace view_ferry {
    namespace {
        constexpr auto OK = ErrorCode::SUCCESS;
        constexpr int WHEEL_NOTCH = 120;
        constexpr unsigned ROWS_PER_NOTCH = 3;
    }  // namespace

    void ListView::on_key_down(const KeyEvent& event) noexcept {
        if (!impl_ || !impl_->host.accepts_input()) {
            return;
        }
        auto& state = *impl_;
        if (event.key == XK_F2) {
            if (event.repeat || event.shift || event.control ||
                !state.host.owner->focused(state.host)) {
                return;
            }
            {
                Impl::SelectionChange change(state);
                if (state.reload(false) != OK) {
                    return;
                }
            }
            if (state.current != NO_SELECTION && state.host.accepts_input() &&
                state.host.owner->focused(state.host)) {
                on_edit_requested();
            }
            return;
        }

        const bool forward = event.key == XK_Down || event.key == XK_Home;
        const bool backward = event.key == XK_Up || event.key == XK_End;
        if (!forward && !backward) {
            return;
        }
        Impl::SelectionChange change(state);
        if (state.reload(false) != OK) {
            return;
        }
        const auto count = state.items.size();
        const auto current = state.current;
        if (forward) {
            const auto start = event.key == XK_Home || current == NO_SELECTION
                                   ? 0
                                   : current + 1;
            for (auto index = start; index < count; ++index) {
                if (state.items[index].enabled) {
                    (void)state.set_index(index);
                    break;
                }
            }
        } else {
            auto index = event.key == XK_End || current == NO_SELECTION
                             ? count
                             : current;
            while (index != 0) {
                if (state.items[--index].enabled) {
                    (void)state.set_index(index);
                    break;
                }
            }
        }
    }

    void ListView::on_mouse_down(const MouseEvent& event) noexcept {
        if (!impl_ || event.button != MouseButton::LEFT ||
            !impl_->host.accepts_input() ||
            !impl_->host.contains(event.position)) {
            return;
        }
        auto& state = *impl_;
        if (state.host.owner->focus(&state.host) != OK ||
            !state.host.accepts_input() ||
            !state.host.contains(event.position)) {
            return;
        }
        Impl::SelectionChange change(state);
        if (state.reload(false) != OK) {
            return;
        }
        state.clamp_first_row(state.host.size.height);
        const auto row =
            static_cast<std::size_t>(event.position.y / state.row_height());
        if (row < state.items.size() - state.first_visible) {
            (void)state.set_index(state.first_visible + row);
        }
    }

    bool ListView::on_mouse_wheel(int delta) noexcept {
        if (!impl_ || delta == 0 || !impl_->host.accepts_input()) {
            return false;
        }
        auto& state = *impl_;
        Impl::SelectionChange change(state);
        if (state.reload(false) != OK) {
            return false;
        }
        const auto height = state.host.size.height;
        state.clamp_first_row(height);
        const auto last = state.last_first_row(height);
        if ((delta > 0 && state.first_visible == 0) ||
            (delta < 0 && state.first_visible == last)) {
            state.wheel_remainder = 0;
            return false;
        }

        const auto accumulated =
            static_cast<std::int64_t>(state.wheel_remainder) + delta;
        const auto notches = accumulated / WHEEL_NOTCH;
        state.wheel_remainder = static_cast<int>(accumulated % WHEEL_NOTCH);
        if (!notches) {
            return true;
        }
        const auto rows =
            ROWS_PER_NOTCH *
            static_cast<std::uint64_t>(notches > 0 ? notches : -notches);
        if (notches > 0) {
            state.first_visible -= static_cast<std::size_t>(
                std::min<std::uint64_t>(rows, state.first_visible));
        } else {
            state.first_visible += static_cast<std::size_t>(
                std::min<std::uint64_t>(rows, last - state.first_visible));
        }
        if (state.first_visible == 0 || state.first_visible == last) {
            state.wheel_remainder = 0;
        }
        state.refresh_native();
        return true;
    }
}  // namespace view_ferry
