// SPDX-License-Identifier: Apache-2.0

#include <X11/keysym.h>

#include <algorithm>
#include <cstdint>
#include <limits>

#include "main_windows_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    namespace {
        using control_detail::Backend;

        std::uint32_t text_code_point(
            xcb_key_symbols_t* keys,
            const xcb_key_press_event_t& event) noexcept {
            if (event.state &
                (XCB_MOD_MASK_CONTROL | XCB_MOD_MASK_1 | XCB_MOD_MASK_4)) {
                return 0;
            }
            const bool shift = (event.state & XCB_MOD_MASK_SHIFT) != 0;
            const auto column = (event.state & XCB_MOD_MASK_5) ? 2 : 0;
            const auto plain =
                xcb_key_symbols_get_keysym(keys, event.detail, column);
            const auto shifted =
                xcb_key_symbols_get_keysym(keys, event.detail, column + 1);
            const bool letter = plain >= XK_a && plain <= XK_z;
            const bool caps = letter && (event.state & XCB_MOD_MASK_LOCK);
            auto key =
                (shift != caps && shifted != XCB_NO_SYMBOL) ? shifted : plain;
            if (letter && shifted == XCB_NO_SYMBOL && shift != caps) {
                key = plain - XK_a + XK_A;
            }
            if ((event.state & XCB_MOD_MASK_2) && !shift &&
                shifted >= XK_KP_0 && shifted <= XK_KP_9) {
                key = shifted;
            }
            if (key >= XK_KP_0 && key <= XK_KP_9) {
                return '0' + key - XK_KP_0;
            }
            if (key >= XK_KP_Multiply && key <= XK_KP_Divide) {
                return '*' + key - XK_KP_Multiply;
            }
            if ((key >= 0x20 && key <= 0x7e) || (key >= 0xa0 && key <= 0xff)) {
                return key;
            }
            // X11 encodes Unicode keysyms as 0x01000000 + scalar value.
            if (key >= 0x01000100 && key <= 0x0110ffff &&
                (key < 0x0100d800 || key > 0x0100dfff)) {
                return key - 0x01000000;
            }
            return 0;
        }

        bool descendant(const Backend* node, const Backend& ancestor) noexcept {
            for (; node; node = node->parent) {
                if (node == &ancestor) {
                    return true;
                }
            }
            return false;
        }

        // The same ancestor clip controls drawing and hit testing. Use wide
        // coordinates until the result has been clipped to the client area.
        struct Bounds {
            std::int64_t x = 0;
            std::int64_t y = 0;
            std::int64_t left = 0;
            std::int64_t top = 0;
            std::int64_t right;
            std::int64_t bottom;

            Bounds(const Backend& control, int width, int height) noexcept
                : right(width), bottom(height) {
                for (auto* node = &control; node; node = node->parent) {
                    if (!node->visible || !node->ready || node->destroying) {
                        right = 0;
                        return;
                    }
                    x += node->position.x;
                    y += node->position.y;
                }
                auto px = x;
                auto py = y;
                for (auto* node = &control; node; node = node->parent) {
                    left = std::max(left, px);
                    top = std::max(top, py);
                    const int inset =
                        node == &control ? 0 : node->child_clip_right_inset;
                    right = std::min(right, px + node->size.width - inset);
                    bottom = std::min(bottom, py + node->size.height);
                    px -= node->position.x;
                    py -= node->position.y;
                }
            }

            bool contains(std::int64_t px, std::int64_t py) const noexcept {
                return px >= left && px < right && py >= top && py < bottom;
            }

            ControlPosition relative(int px, int py) const noexcept {
                // Keep real drag coordinates beyond the clip. A callback
                // can move its control before the next event arrives.
                const auto coordinate = [](std::int64_t value) {
                    return static_cast<int>(std::max<std::int64_t>(
                        std::numeric_limits<int>::min(),
                        std::min<std::int64_t>(
                            value, std::numeric_limits<int>::max())));
                };
                return {coordinate(px - x), coordinate(py - y)};
            }
        };
    }  // namespace

    void MainWindows::Impl::paint() noexcept {
        dirty = false;
        Activity guard(*this);
        // Protected composition hooks cannot mutate this traversal either.
        LayoutScope scope(*this);
        auto* canvas = cairo_create(surface);
        // Compose one complete frame on an XCB-compatible group. Expose and
        // resize never leave pixels from the previous control geometry.
        cairo_push_group_with_content(canvas, CAIRO_CONTENT_COLOR);
        control_detail::x11_detail::set_color(canvas, theme.background);
        cairo_paint(canvas);
        for (const auto& binding : observation_bindings) {
            auto& control = *binding.control;
            const Bounds bounds(control, width, height);
            if (bounds.right <= bounds.left || bounds.bottom <= bounds.top) {
                continue;
            }
            cairo_save(canvas);
            cairo_rectangle(canvas, bounds.left, bounds.top,
                            bounds.right - bounds.left,
                            bounds.bottom - bounds.top);
            cairo_clip(canvas);
            cairo_translate(canvas, bounds.x, bounds.y);
            control.paint(canvas);
            cairo_restore(canvas);
        }
        if (popup) {
            paint_popup(canvas);
        }
        cairo_pop_group_to_source(canvas);
        cairo_paint(canvas);
        cairo_destroy(canvas);
        cairo_surface_flush(surface);
    }

    bool MainWindows::Impl::focused(const Backend& target) const noexcept {
        return focus_target == &target;
    }

    bool MainWindows::Impl::focused_subtree(
        const Backend& target) const noexcept {
        return descendant(focus_target, target);
    }

    ErrorCode MainWindows::Impl::focus(Backend* target,
                                       bool if_unset) noexcept {
        if (target &&
            (!visible || !target->accepts_input() || target->owner != this)) {
            return ErrorCode::INVALID_STATE;
        }
        if (if_unset && focus_target) {
            return ErrorCode::SUCCESS;
        }
        if (focus_target != target) {
            auto* previous = focus_target;
            focus_target = target;
            pressed_keys.reset();
            if (previous) {
                previous->focus_changed(false);
            }
            if (target && focus_target == target) {
                target->focus_changed(true);
            }
        }
        return focus_target == target ? ErrorCode::SUCCESS
                                      : ErrorCode::INVALID_STATE;
    }

    MainWindows::Impl::Backend* MainWindows::Impl::adjacent_sibling(
        const Backend& target, bool reverse) const noexcept {
        if (target.owner != this) {
            return nullptr;
        }
        const auto count = observation_bindings.size();
        std::size_t index = 0;
        while (index < count &&
               observation_bindings[index].control != &target) {
            ++index;
        }
        if (index == count) {
            return nullptr;
        }
        for (std::size_t i = 0; i < count; ++i) {
            index = reverse ? (index ? index - 1 : count - 1)
                            : (index + 1 == count ? 0 : index + 1);
            auto* candidate = observation_bindings[index].control;
            if (candidate->owner == this &&
                candidate->parent == target.parent && candidate->ready &&
                !candidate->destroying) {
                return candidate;
            }
        }
        return nullptr;
    }

    void MainWindows::Impl::move_tab_focus(bool reverse) noexcept {
        const auto count = observation_bindings.size();
        std::size_t index = reverse ? 0 : count;
        for (std::size_t i = 0; i < count; ++i) {
            if (observation_bindings[i].control == focus_target) {
                index = i;
                break;
            }
        }
        for (std::size_t i = 0; i < count; ++i) {
            index = reverse ? (index ? index - 1 : count - 1)
                            : (index >= count - 1 ? 0 : index + 1);
            auto* target = observation_bindings[index].control;
            if (target->accepts_input() && target->tab_stop()) {
                focus(target);
                return;
            }
        }
    }

    void MainWindows::Impl::cancel_subtree_input(Backend& root) noexcept {
        if (popup) {
            dismiss_popup(root);
        }
        if (descendant(hovered, root)) {
            auto* previous = hovered;
            hovered = nullptr;
            previous->track_pointer({-1, -1});
        }
        if (descendant(pressed, root)) {
            auto* previous = pressed;
            pressed = nullptr;
            if (previous != focus_target) {
                previous->cancel_interaction();
            }
        }
        if (descendant(focus_target, root)) {
            focus(nullptr);
        }
    }

    void MainWindows::Impl::reset_input() noexcept {
        pressed_keys.reset();
        if (hovered) {
            cancel_subtree_input(*hovered);
        }
        if (pressed) {
            cancel_subtree_input(*pressed);
        }
        focus(nullptr);
    }

    void MainWindows::Impl::cancel_popup_input(Backend& owner) noexcept {
        auto* pointer_target = pressed;
        auto* keyboard_target = pressed_keys.any() && focus_target != &owner
                                    ? focus_target
                                    : nullptr;
        pressed = nullptr;
        pressed_keys.reset();
        // The owner is already entering its popup. Its cancellation callback
        // may dismiss that popup (for example, an opening ComboBox).
        if (pointer_target == &owner) {
            (void)owner.release_pointer();
        } else if (pointer_target) {
            pointer_target->cancel_interaction();
        }
        if (keyboard_target && keyboard_target != pointer_target &&
            keyboard_target == focus_target) {
            keyboard_target->cancel_interaction();
        }
    }

    bool MainWindows::Impl::inside_clip(const Backend& target,
                                        ControlPosition point) const noexcept {
        const Bounds bounds(target, width, height);
        return bounds.contains(bounds.x + point.x, bounds.y + point.y);
    }

    MainWindows::Impl::Backend* MainWindows::Impl::hit_test(int x,
                                                            int y) noexcept {
        for (auto it = observation_bindings.rbegin();
             it != observation_bindings.rend(); ++it) {
            auto* target = it->control;
            if (Bounds(*target, width, height).contains(x, y)) {
                return target;
            }
        }
        return nullptr;
    }

    void MainWindows::Impl::pointer(int x, int y, int type,
                                    MouseButton button) noexcept {
        auto* target = pressed ? pressed : hit_test(x, y);
        if (type == XCB_LEAVE_NOTIFY && !pressed) {
            target = nullptr;
        }
        if (hovered != target && hovered) {
            auto* previous = hovered;
            hovered = nullptr;
            previous->track_pointer({-1, -1});
        }
        if (!target || !target->accepts_input()) {
            return;
        }
        hovered = target;
        const Bounds bounds(*target, width, height);
        const auto point = bounds.relative(x, y);
        if (type == XCB_BUTTON_PRESS) {
            if (button == MouseButton::LEFT) {
                if (pressed) {
                    return;
                }
                pressed = target;
            }
            target->mouse_down({point, button});
        } else if (type == XCB_BUTTON_RELEASE) {
            if (button == MouseButton::LEFT) {
                if (!pressed) {
                    return;
                }
                pressed = nullptr;
            }
            target->mouse_up({point, button});
            if (!bounds.contains(x, y)) {
                hovered = nullptr;
            }
        } else {
            target->mouse_move(point);
        }
    }

    void MainWindows::Impl::keyboard(const xcb_key_press_event_t& event,
                                     bool down, bool repeat) noexcept {
        const auto symbol = xcb_key_symbols_get_keysym(keys, event.detail, 0);
        const bool shift = (event.state & XCB_MOD_MASK_SHIFT) != 0;
        if (event.state & (XCB_MOD_MASK_1 | XCB_MOD_MASK_4)) {
            if (!down && focus_target && pressed_keys.test(event.detail)) {
                pressed_keys.reset();
                if (pressed == focus_target) {
                    pressed = nullptr;
                }
                focus_target->cancel_interaction();
            }
            return;
        }
        if (symbol == XK_Tab || symbol == XK_ISO_Left_Tab) {
            if (down) {
                move_tab_focus(shift);
            }
            return;
        }
        if (!focus_target || !focus_target->accepts_input()) {
            return;
        }
        auto* target = focus_target;
        if ((repeat || !down) && !pressed_keys.test(event.detail)) {
            return;
        }
        if (down && (symbol == XK_Menu || (shift && symbol == XK_F10))) {
            if (target->offer_context_menu({{0, 0}, true}) ||
                target != focus_target || !target->accepts_input()) {
                return;
            }
        }
        const unsigned int key =
            symbol == XK_Return || symbol == XK_KP_Enter ? 13u : symbol;
        const KeyEvent input = {key, repeat, shift,
                                (event.state & XCB_MOD_MASK_CONTROL) != 0};
        pressed_keys.set(event.detail, down);
        if (down) {
            const auto code_point = text_code_point(keys, event);
            target->key_down(input);
            // A callback may move focus, hide its subtree or open a popup.
            // Never type a character into a different editor.
            if (code_point && target == focus_target &&
                pressed_keys.test(event.detail)) {
                target->text_input(code_point);
            }
        } else {
            target->key_up(input);
        }
    }

    void MainWindows::Impl::handle_event(const xcb_generic_event_t& event,
                                         bool repeat) noexcept {
        const int type = event.response_type & 0x7f;
        if (clipboard_event(event) || (popup && popup_event(event, repeat))) {
            return;
        }
        if (type == XCB_CLIENT_MESSAGE) {
            const auto& message =
                reinterpret_cast<const xcb_client_message_event_t&>(event);
            if (message.window == window && message.format == 32 &&
                message.type == protocols &&
                message.data.data32[0] == delete_window) {
                request_native_close(false);
            }
            return;
        }
        if (type == XCB_DESTROY_NOTIFY) {
            const auto& notice =
                reinterpret_cast<const xcb_destroy_notify_event_t&>(event);
            if (notice.window == window) {
                request_native_close(true);
            }
            return;
        }
        Activity guard(*this);
        if (type == XCB_MAP_NOTIFY || type == XCB_UNMAP_NOTIFY) {
            const auto affected =
                type == XCB_MAP_NOTIFY
                    ? reinterpret_cast<const xcb_map_notify_event_t&>(event)
                          .window
                    : reinterpret_cast<const xcb_unmap_notify_event_t&>(event)
                          .window;
            // Ignore older notifications after a synchronous hide/show.
            // Keep real unmap/map transitions in order even if both have
            // happened by the time the UI processes the first notification.
            const auto current =
                !visibility_sequence ||
                event.full_sequence - visibility_sequence < 0x80000000u;
            if (affected == window && current &&
                !(event.response_type & 0x80)) {
                apply_visibility(type == XCB_MAP_NOTIFY);
            }
            return;
        }
        if (type == XCB_CONFIGURE_NOTIFY) {
            const auto& notice =
                reinterpret_cast<const xcb_configure_notify_event_t&>(event);
            if (notice.window == window && notice.width && notice.height) {
                resize(notice.width, notice.height);
            }
        } else if (type == XCB_EXPOSE) {
            repaint();
        } else if (type == XCB_FOCUS_OUT) {
            reset_input();
        } else if (type == XCB_MAPPING_NOTIFY) {
            auto mapping =
                reinterpret_cast<const xcb_mapping_notify_event_t&>(event);
            xcb_refresh_keyboard_mapping(keys, &mapping);
        } else if (visible) {
            if (type == XCB_BUTTON_PRESS || type == XCB_BUTTON_RELEASE) {
                const auto& button =
                    reinterpret_cast<const xcb_button_press_event_t&>(event);
                if (button.detail == XCB_BUTTON_INDEX_4 ||
                    button.detail == XCB_BUTTON_INDEX_5) {
                    if (type == XCB_BUTTON_PRESS) {
                        if (auto* target =
                                hit_test(button.event_x, button.event_y)) {
                            target->mouse_wheel(
                                button.detail == XCB_BUTTON_INDEX_4 ? 120
                                                                    : -120);
                        }
                    }
                } else if (button.detail >= XCB_BUTTON_INDEX_1 &&
                           button.detail <= XCB_BUTTON_INDEX_3) {
                    const auto which = button.detail == XCB_BUTTON_INDEX_1
                                           ? MouseButton::LEFT
                                       : button.detail == XCB_BUTTON_INDEX_2
                                           ? MouseButton::MIDDLE
                                           : MouseButton::RIGHT;
                    pointer(button.event_x, button.event_y, type, which);
                }
            } else if (type == XCB_MOTION_NOTIFY) {
                const auto& motion =
                    reinterpret_cast<const xcb_motion_notify_event_t&>(event);
                pointer(motion.event_x, motion.event_y, type);
            } else if (type == XCB_LEAVE_NOTIFY) {
                const auto& leave =
                    reinterpret_cast<const xcb_leave_notify_event_t&>(event);
                pointer(leave.event_x, leave.event_y, type);
            } else if (type == XCB_KEY_PRESS || type == XCB_KEY_RELEASE) {
                keyboard(reinterpret_cast<const xcb_key_press_event_t&>(event),
                         type == XCB_KEY_PRESS, repeat);
            }
        }
    }
}  // namespace view_ferry
