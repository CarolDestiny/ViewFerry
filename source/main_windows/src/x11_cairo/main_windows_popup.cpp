// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cstdint>

#include "main_windows_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    namespace {
        constexpr auto NO_ITEM = static_cast<std::size_t>(-1);
        constexpr auto OK = ErrorCode::SUCCESS;
        using control_detail::PopupItem;

        int fit(std::int64_t value, int high) noexcept {
            return static_cast<int>(
                std::max<std::int64_t>(0, std::min<std::int64_t>(high, value)));
        }
    }  // namespace

    // Stack-owned for one call to show_popup. The paint and hit-test paths
    // both use client coordinates, even after an anchor layout change.
    struct MainWindows::Impl::Popup {
        Backend& owner;
        const std::vector<PopupItem>& items;
        ControlPosition point;
        int x = 0;
        int y = 0;
        int width = 0;
        int row_height = 0;
        std::size_t first = 0;
        std::size_t rows = 0;
        std::size_t cursor = NO_ITEM;
        std::size_t pressed = NO_ITEM;
        std::size_t selection = NO_ITEM;
        bool done = false;
        ErrorCode status = OK;

        Popup(Backend& anchor, ControlPosition where,
              const std::vector<PopupItem>& entries) noexcept
            : owner(anchor), items(entries), point(where) {}

        bool selectable(std::size_t index) const noexcept {
            return index < items.size() && items[index].enabled &&
                   !items[index].separator;
        }

        void reveal() noexcept {
            if (cursor < first) {
                first = cursor;
            } else if (cursor != NO_ITEM && cursor - first >= rows) {
                first = cursor - rows + 1;
            }
        }

        void layout(int w, int h) noexcept {
            auto px = static_cast<std::int64_t>(point.x);
            auto py = static_cast<std::int64_t>(point.y);
            for (auto* node = &owner; node; node = node->parent) {
                px += node->position.x;
                py += node->position.y;
            }
            const int requested =
                static_cast<int>(owner.theme.font_size * 1.5f) +
                owner.theme.spacing;
            row_height = std::max(1, std::min(std::max(30, requested), h - 2));
            width = std::max(1, std::min(w, std::max(180, owner.size.width)));
            rows = std::min<std::size_t>(
                items.size(), std::max(1, std::min(12, (h - 2) / row_height)));
            first = std::min(first, items.size() - rows);
            reveal();
            const int extent = height();
            x = fit(px, w - width);
            if (py + extent > h) {
                const auto above = py - point.y - extent;
                py = above >= 0 ? above : py;
            }
            y = fit(py, h - extent);
        }

        int height() const noexcept {
            return static_cast<int>(rows) * row_height + 2;
        }

        std::size_t hit(int px, int py) const noexcept {
            if (px <= x || py <= y || px >= x + width - 1 ||
                py >= y + height() - 1) {
                return NO_ITEM;
            }
            return first + static_cast<std::size_t>((py - y - 1) / row_height);
        }

        void move(bool reverse, bool edge = false) noexcept {
            const auto count = items.size();
            auto pos = edge ? NO_ITEM : cursor;
            for (std::size_t step = 0; step < count; ++step) {
                if (reverse) {
                    pos = pos == NO_ITEM || !pos ? count - 1 : pos - 1;
                } else {
                    pos = pos == NO_ITEM || pos + 1 == count ? 0 : pos + 1;
                }
                if (selectable(pos)) {
                    cursor = pos;
                    reveal();
                    return;
                }
            }
        }

        void key(xcb_keysym_t symbol, bool repeat) noexcept {
            switch (symbol) {
                case XK_Home:
                case XK_End:
                    move(symbol == XK_End, true);
                    break;
                case XK_Up:
                case XK_Down:
                    move(symbol == XK_Up);
                    break;
                case XK_Return:
                case XK_KP_Enter:
                case XK_space:
                    if (!repeat && selectable(cursor)) {
                        selection = cursor;
                        done = true;
                    }
                    break;
                case XK_Escape:
                case XK_F4:
                case XK_Tab:
                case XK_ISO_Left_Tab:
                    if (!repeat) {
                        done = true;
                    }
                    break;
            }
        }

        void button(const xcb_button_press_event_t& event, bool down) noexcept {
            const auto row = hit(event.event_x, event.event_y);
            if (event.detail == XCB_BUTTON_INDEX_4 ||
                event.detail == XCB_BUTTON_INDEX_5) {
                if (down) {
                    if (event.detail == XCB_BUTTON_INDEX_4 && first) {
                        --first;
                    } else if (event.detail == XCB_BUTTON_INDEX_5 &&
                               first + rows < items.size()) {
                        ++first;
                    }
                    pressed = cursor = NO_ITEM;
                }
                return;
            }
            if (down) {
                if (row == NO_ITEM) {
                    done = true;
                }
                cursor = pressed = selectable(row) ? row : NO_ITEM;
            } else if (pressed != NO_ITEM) {
                if (pressed == row && selectable(row)) {
                    selection = row;
                    done = true;
                }
                pressed = NO_ITEM;
            }
        }

        ErrorCode paint(cairo_t* canvas, const Theme& theme) const noexcept {
            using namespace control_detail::x11_detail;
            cairo_save(canvas);
            cairo_translate(canvas, x, y);
            const ControlSize size{width, height()};
            rounded_rect(canvas, 0.5, size, theme.radius);
            set_color(canvas, theme.surface);
            cairo_fill_preserve(canvas);
            set_color(canvas, theme.border);
            cairo_set_line_width(canvas, 1);
            cairo_stroke_preserve(canvas);
            cairo_clip(canvas);
            ErrorCode result = OK;
            for (std::size_t i = 0; i < rows; ++i) {
                const auto index = first + i;
                const auto& item = items[index];
                const int top = 1 + static_cast<int>(i) * row_height;
                if (item.separator) {
                    set_color(canvas, theme.border);
                    cairo_rectangle(canvas, 5, top + row_height / 2,
                                    std::max(0, width - 10), 1);
                    cairo_fill(canvas);
                    continue;
                }
                if (index == cursor) {
                    set_color(canvas, index == pressed ? theme.pressed
                                                       : theme.selection);
                    cairo_rectangle(canvas, 1, top, std::max(0, width - 2),
                                    row_height);
                    cairo_fill(canvas);
                }
                if (item.checked) {
                    set_color(canvas, item.enabled ? theme.accent
                                                   : theme.disabled_text);
                    cairo_set_line_width(canvas, 2);
                    const auto y_mid = top + row_height / 2;
                    cairo_move_to(canvas, 7, y_mid);
                    cairo_line_to(canvas, 11, y_mid + 4);
                    cairo_line_to(canvas, 18, y_mid - 4);
                    cairo_stroke(canvas);
                }
                result = draw_text(
                    canvas, item.text, theme, theme.font_size,
                    {25, top, width - 34, row_height},
                    item.enabled ? theme.text : theme.disabled_text, false);
                if (result != OK) {
                    break;
                }
            }
            if (rows < items.size()) {
                const double available = height() - 4.0;
                const double length =
                    std::max(4.0, available * rows / items.size());
                const double offset =
                    (available - length) * first / (items.size() - rows);
                set_color(canvas, theme.muted);
                cairo_rectangle(canvas, width - 5, offset + 2, 3, length);
                cairo_fill(canvas);
            }
            cairo_restore(canvas);
            return result == OK ? cairo_result(cairo_status(canvas)) : result;
        }
    };

    ErrorCode MainWindows::Impl::show_popup(Backend& owner,
                                            ControlPosition point,
                                            const std::vector<PopupItem>& items,
                                            std::size_t initial,
                                            std::size_t& selection) noexcept {
        if (items.empty()) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (!local_thread() || !visible || !window || !active || popup ||
            close_pending || layout_depth || owner.owner != this ||
            !owner.accepts_input()) {
            return ErrorCode::INVALID_STATE;
        }
        Popup current(owner, point, items);
        if (current.selectable(initial)) {
            current.cursor = initial;
        }
        current.layout(width, height);
        popup = &current;
        cancel_popup_input(owner);
        repaint();
        run_loop();
        popup = nullptr;
        repaint();
        if (current.status == OK) {
            selection = !close_pending && owner.accepts_input()
                            ? current.selection
                            : NO_ITEM;
        }
        return current.status;
    }

    void MainWindows::Impl::dismiss_popup(Backend& owner) noexcept {
        if (popup) {
            for (auto* node = &popup->owner; node; node = node->parent) {
                if (node == &owner) {
                    popup->selection = NO_ITEM;
                    popup->done = true;
                    break;
                }
            }
        }
    }

    bool MainWindows::Impl::finish_modal() noexcept {
        return close_pending || popup->done || !visible ||
               !popup->owner.accepts_input();
    }

    void MainWindows::Impl::paint_popup(cairo_t* canvas) noexcept {
        popup->layout(width, height);
        popup->status = popup->paint(canvas, theme);
        if (popup->status != OK) {
            popup->done = true;
        }
    }

    bool MainWindows::Impl::popup_event(const xcb_generic_event_t& event,
                                        bool repeat) noexcept {
        const auto type = event.response_type & 0x7f;
        popup->layout(width, height);
        switch (type) {
            case XCB_FOCUS_OUT:
                popup->done = true;
                return false;
            case XCB_KEY_PRESS: {
                const auto& key =
                    reinterpret_cast<const xcb_key_press_event_t&>(event);
                popup->key(xcb_key_symbols_get_keysym(keys, key.detail, 0),
                           repeat);
                break;
            }
            case XCB_BUTTON_PRESS:
            case XCB_BUTTON_RELEASE:
                popup->button(
                    reinterpret_cast<const xcb_button_press_event_t&>(event),
                    type == XCB_BUTTON_PRESS);
                break;
            case XCB_MOTION_NOTIFY: {
                const auto& e =
                    reinterpret_cast<const xcb_motion_notify_event_t&>(event);
                const auto row = popup->hit(e.event_x, e.event_y);
                const auto next = popup->selectable(row) ? row : NO_ITEM;
                if (next == popup->cursor) {
                    return true;
                }
                popup->cursor = next;
                break;
            }
            case XCB_KEY_RELEASE:
            case XCB_LEAVE_NOTIFY:
                return true;
            default:
                return false;
        }
        repaint();
        return true;
    }
}  // namespace view_ferry
