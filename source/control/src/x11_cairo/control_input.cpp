// SPDX-License-Identifier: Apache-2.0

#include "../control_backend.hpp"

namespace view_ferry {
    namespace control_detail {
        bool Backend::accepts_input() const noexcept {
            for (auto* node = this; node; node = node->parent) {
                if (!node->ready || node->destroying || !node->visible ||
                    !node->enabled) {
                    return false;
                }
            }
            return owner != nullptr;
        }

        bool Backend::contains(ControlPosition point) const noexcept {
            return point.x >= 0 && point.y >= 0 && point.x < size.width &&
                   point.y < size.height && owner &&
                   owner->inside_clip(*this, point);
        }

        void Backend::track_pointer(ControlPosition point) noexcept {
            if (!owner || !ready) {
                return;
            }
            const bool inside = contains(point) && accepts_input();
            if (tracking_mouse == inside) {
                return;
            }
            Host::Activity guard(*owner);
            tracking_mouse = inside;
            hover_progress = inside ? 1.0f : 0.0f;
            if (inside) {
                control.on_mouse_enter();
            } else {
                control.on_mouse_leave();
            }
            repaint();
        }

        bool Backend::begin_press() noexcept {
            if (!accepts_input() || owner->focus(this) != ErrorCode::SUCCESS ||
                !accepts_input()) {
                return false;
            }
            // X11 delivers release to the top-level window that received the
            // press. The host routes both events to the same logical control.
            pointer_pressed = true;
            return true;
        }

        bool Backend::release_pointer() noexcept {
            const bool pressed = pointer_pressed;
            pointer_pressed = false;
            return pressed;
        }

        void Backend::cancel_interaction() noexcept {
            if (!owner || !ready) {
                return;
            }
            Host::Activity guard(*owner);
            control.on_cancel_interaction();
            if (release_pointer()) {
                control.on_mouse_capture_lost();
            }
            track_pointer({-1, -1});
        }

        void Backend::mouse_down(const MouseEvent& event) noexcept {
            if (accepts_input() && contains(event.position)) {
                Host::Activity guard(*owner);
                track_pointer(event.position);
                if (accepts_input()) {
                    control.on_mouse_down(event);
                }
            }
        }

        void Backend::mouse_up(const MouseEvent& event) noexcept {
            if (accepts_input()) {
                Host::Activity guard(*owner);
                track_pointer(event.position);
                if (accepts_input()) {
                    control.on_mouse_up(event);
                    if (event.button == MouseButton::RIGHT &&
                        contains(event.position)) {
                        offer_context_menu({event.position, false});
                    }
                }
            }
        }

        void Backend::mouse_wheel(int delta) noexcept {
            if (!owner) {
                return;
            }
            Host::Activity guard(*owner);
            for (auto* node = this; node; node = node->parent) {
                if (node->accepts_input() &&
                    node->control.on_mouse_wheel(delta)) {
                    return;
                }
            }
        }

        bool Backend::offer_context_menu(
            const ContextMenuEvent& event) noexcept {
            if (!accepts_input()) {
                return false;
            }
            Host::Activity guard(*owner);
            return control.on_context_menu(event);
        }

        void Backend::mouse_move(ControlPosition point) noexcept {
            if (accepts_input()) {
                Host::Activity guard(*owner);
                track_pointer(point);
                if (accepts_input()) {
                    control.on_mouse_move({point, MouseButton::NONE});
                }
            }
        }

        void Backend::key_down(const KeyEvent& event) noexcept {
            if (accepts_input()) {
                Host::Activity guard(*owner);
                control.on_key_down(event);
            }
        }

        void Backend::text_input(std::uint32_t code_point) noexcept {
            if (accepts_input()) {
                Host::Activity guard(*owner);
                control.on_text_input({code_point});
            }
        }

        void Backend::key_up(const KeyEvent& event) noexcept {
            if (accepts_input()) {
                Host::Activity guard(*owner);
                control.on_key_up(event);
            }
        }

        void Backend::focus_changed(bool focused) noexcept {
            if (!owner || !ready) {
                return;
            }
            Host::Activity guard(*owner);
            if (focused) {
                {
                    Host::LayoutScope scope(*owner);
                    for (auto* ancestor = parent;
                         ancestor && owner->focused(*this) && accepts_input();
                         ancestor = ancestor->parent) {
                        ancestor->control.on_descendant_focus(control);
                    }
                }
                if (accepts_input() && owner->focused(*this)) {
                    control.on_focus_gained();
                }
            } else {
                cancel_interaction();
                control.on_focus_lost();
            }
            repaint();
        }

        bool Backend::tab_stop() const noexcept {
            return accepts_input() && control.on_tab_stop();
        }
    }  // namespace control_detail
}  // namespace view_ferry
