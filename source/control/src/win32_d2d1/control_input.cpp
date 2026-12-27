// SPDX-License-Identifier: Apache-2.0

#include "../control_backend.hpp"

namespace view_ferry {
    namespace control_detail {
        bool Backend::accepts_input() const noexcept {
            if (!ready || destroying || !enabled || !visible ||
                !IsWindowVisible(window)) {
                return false;
            }
            for (HWND ancestor = window; ancestor;
                 ancestor = GetAncestor(ancestor, GA_PARENT)) {
                if (!IsWindowEnabled(ancestor)) {
                    return false;
                }
            }
            return true;
        }

        void Backend::release_subtree_focus(HWND subtree) noexcept {
            const auto contains_focus = [subtree]() noexcept {
                const auto focus = GetFocus();
                return focus && (focus == subtree || IsChild(subtree, focus));
            };
            if (!contains_focus()) {
                return;
            }
            // Hiding or disabling a parent can leave its child as the native
            // focus window. Keep Tab available at the top of a usable window.
            const auto root = GetAncestor(subtree, GA_ROOT);
            if (root && root != subtree && IsWindowVisible(root) &&
                IsWindowEnabled(root)) {
                SetFocus(root);
            }
            if (contains_focus()) {
                SetFocus(nullptr);
            }
        }

        bool Backend::offer_context_menu(
            const ContextMenuEvent& event) noexcept {
            if (!control.on_context_menu(event)) {
                return false;
            }
            // Native popup menus may consume a modifier's release message.
            shift_down = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            control_down = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            return true;
        }

        bool Backend::contains(ControlPosition point) const noexcept {
            RECT bounds = {};
            return GetClientRect(window, &bounds) &&
                   PtInRect(&bounds, {point.x, point.y});
        }

        void Backend::track_pointer(ControlPosition point) noexcept {
            const bool inside = contains(point) && accepts_input();
            if (tracking_mouse == inside) {
                return;
            }
            TRACKMOUSEEVENT track = {};
            track.cbSize = sizeof(track);
            track.hwndTrack = window;
            track.dwFlags = inside ? TME_LEAVE : TME_LEAVE | TME_CANCEL;
            if (!TrackMouseEvent(&track) && inside) {
                return;
            }
            tracking_mouse = inside;
            animate_hover();
            if (inside) {
                control.on_mouse_enter();
            } else {
                control.on_mouse_leave();
            }
        }

        // Already inside the input message. Pumping here could deliver the
        // corresponding release before the press has been recorded.
        bool Backend::begin_press() noexcept {
            if (!accepts_input()) {
                return false;
            }
            SetFocus(window);
            if (GetFocus() != window || !accepts_input()) {
                return false;
            }
            SetCapture(window);
            return GetCapture() == window;
        }

        bool Backend::release_pointer() noexcept {
            return GetCapture() == window && ReleaseCapture();
        }

        void Backend::cancel_interaction() noexcept {
            // Focus can move before the modifier or character message arrives.
            shift_down = false;
            control_down = false;
            pending_high_surrogate = 0;
            ++composition_generation;
            control.on_cancel_interaction();
            release_pointer();
            if (tracking_mouse) {
                track_pointer({-1, -1});
            }
        }
    }  // namespace control_detail
}  // namespace view_ferry
