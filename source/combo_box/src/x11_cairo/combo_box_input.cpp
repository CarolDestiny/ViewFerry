// SPDX-License-Identifier: Apache-2.0

#include <glib.h>

#include <algorithm>
#include <utility>

#include "../combo_box_impl.hpp"

namespace view_ferry {
    namespace {
        constexpr auto OK = ErrorCode::SUCCESS;
        constexpr unsigned KEY_ENTER = 13;

        bool continuation(char byte) noexcept {
            return (static_cast<unsigned char>(byte) & 0xc0u) == 0x80u;
        }

        std::size_t preceding(const std::string& text,
                              std::size_t offset) noexcept {
            while (offset && continuation(text[--offset])) {
            }
            return offset;
        }

        std::size_t following(const std::string& text,
                              std::size_t offset) noexcept {
            if (offset < text.size()) {
                do {
                    ++offset;
                } while (offset < text.size() && continuation(text[offset]));
            }
            return offset;
        }

        unsigned shortcut(unsigned key) noexcept {
            return key >= 'a' && key <= 'z' ? key - 'a' + 'A' : key;
        }
    }  // namespace

    bool ComboBox::Impl::has_keyboard_focus() const noexcept {
        return host.accepts_input() && host.owner->focused(host);
    }

    void ComboBox::Impl::cancel_popup() noexcept {
        if (popup_open && !popup_cancelled) {
            popup_cancelled = true;
            if (host.owner) {
                host.owner->dismiss_popup(host);
            }
        }
    }

    ErrorCode ComboBox::Impl::open_popup() noexcept {
        if (popup_open || values.empty() || !has_keyboard_focus()) {
            return ErrorCode::INVALID_STATE;
        }

        std::vector<control_detail::PopupItem> items;
        try {
            items.reserve(values.size());
            for (std::size_t row = 0; row < values.size(); ++row) {
                control_detail::PopupItem item;
                item.text = values[row].text;
                item.enabled = values[row].enabled;
                item.checked = row == index;
                items.push_back(std::move(item));
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto generation = options_generation;
        auto row = NO_SELECTION;
        clear_composition();
        popup_open = true;
        popup_cancelled = false;
        refresh();
        const auto status = host.owner->show_popup(host, {0, host.size.height},
                                                   items, index, row);
        popup_open = false;
        refresh();
        if (status != OK || popup_cancelled ||
            generation != options_generation || !available(row) ||
            !has_keyboard_focus()) {
            return status;
        }
        return select_from_input(row);
    }

    void ComboBox::on_mouse_down(const MouseEvent& event) noexcept {
        if (!impl_ || event.button != MouseButton::LEFT) {
            return;
        }
        auto& state = *impl_;
        if (!state.host.contains(event.position) || !state.host.begin_press()) {
            return;
        }
        const bool arrow =
            event.position.x >= state.host.size.width - state.dropdown_width();
        if (state.editable && !arrow) {
            state.selecting = true;
            state.set_caret(event.position, false);
        } else {
            state.pressed = true;
        }
        state.refresh();
    }

    void ComboBox::on_mouse_move(const MouseEvent& event) noexcept {
        if (impl_->selecting) {
            impl_->set_caret(event.position, true);
        }
    }

    void ComboBox::on_mouse_up(const MouseEvent& event) noexcept {
        auto& state = *impl_;
        if (event.button != MouseButton::LEFT ||
            (!state.pressed && !state.selecting)) {
            return;
        }
        const bool over_arrow =
            event.position.x >= state.host.size.width - state.dropdown_width();
        const bool activate = state.pressed &&
                              state.host.contains(event.position) &&
                              (!state.editable || over_arrow);
        if (state.selecting) {
            state.set_caret(event.position, true);
        }
        state.pressed = state.selecting = false;
        (void)state.host.release_pointer();
        state.refresh();
        if (activate) {
            (void)state.open_popup();
        }
    }

    void ComboBox::on_mouse_capture_lost() noexcept {
        impl_->pressed = impl_->selecting = false;
        impl_->refresh();
    }

    void ComboBox::on_cancel_interaction() noexcept {
        auto& state = *impl_;
        state.pressed = state.selecting = false;
        ++state.edit_generation;
        state.cancel_popup();
        state.clear_composition();
        state.refresh();
    }

    void ComboBox::on_key_down(const KeyEvent& event) noexcept {
        auto& state = *impl_;
        if (!state.has_keyboard_focus() || state.popup_open) {
            return;
        }
        const auto key = event.key;
        const bool enter =
            key == KEY_ENTER || key == XK_Return || key == XK_KP_Enter;
        if ((enter && state.editable) || key == XK_Escape) {
            if (!event.repeat && !event.shift && !event.control &&
                !state.composition_active) {
                if (enter) {
                    on_submit();
                } else {
                    on_cancel();
                }
            }
            return;
        }
        if (key == XK_F4 || (!state.editable && (key == XK_space || enter))) {
            if (!event.repeat && !state.composition_active) {
                (void)state.open_popup();
            }
            return;
        }
        if (state.composition_active) {
            return;
        }
        if (key == XK_Down || (!state.editable && key == XK_Right)) {
            state.select_relative(true);
        } else if (key == XK_Up || (!state.editable && key == XK_Left)) {
            state.select_relative(false);
        } else if (state.editable) {
            state.edit_key(event);
        }
    }

    void ComboBox::on_text_input(const TextInputEvent& event) noexcept {
        auto& state = *impl_;
        const auto point = event.code_point;
        if (!state.editable || state.popup_open ||
            !state.has_keyboard_focus() || point < 0x20 || point == 0x7f ||
            !g_unichar_validate(point)) {
            return;
        }
        char bytes[6];
        const auto length = g_unichar_to_utf8(point, bytes);
        state.replace_selection(bytes, static_cast<std::size_t>(length));
    }

    void ComboBox::on_text_composition(
        const TextCompositionEvent& event) noexcept {
        auto& state = *impl_;
        if (event.phase == TextCompositionPhase::CANCEL) {
            if (state.clear_composition()) {
                state.refresh();
            }
            return;
        }
        if (!state.editable || state.popup_open ||
            !state.has_keyboard_focus() || !Impl::valid_utf8(event.text)) {
            return;
        }
        if (event.phase == TextCompositionPhase::COMMIT) {
            state.clear_composition();
            state.refresh();
            state.replace_selection(event.text.data(), event.text.size());
        } else {
            try {
                state.composition = event.text;
                state.composition_active = true;
            } catch (...) {
                return;
            }
            state.refresh();
        }
    }

    void ComboBox::Impl::edit_key(const KeyEvent& event) noexcept {
        if (event.control) {
            const auto key = shortcut(event.key);
            if (key == 'A') {
                anchor = 0;
                caret = edit_text.size();
                ++edit_generation;
                refresh();
            } else if (!event.repeat &&
                       (key == 'C' || key == 'X' || key == 'V')) {
                edit_clipboard(key);
            }
            return;
        }
        auto next = caret;
        switch (event.key) {
            case XK_Home:
            case XK_KP_Home:
                next = 0;
                break;
            case XK_End:
            case XK_KP_End:
                next = edit_text.size();
                break;
            case XK_Left:
            case XK_KP_Left:
                next = anchor != caret && !event.shift
                           ? std::min(anchor, caret)
                           : preceding(edit_text, caret);
                break;
            case XK_Right:
            case XK_KP_Right:
                next = anchor != caret && !event.shift
                           ? std::max(anchor, caret)
                           : following(edit_text, caret);
                break;
            case XK_BackSpace:
            case XK_Delete:
            case XK_KP_Delete: {
                const auto previous = anchor;
                if (anchor == caret) {
                    anchor = event.key == XK_BackSpace
                                 ? preceding(edit_text, caret)
                                 : following(edit_text, caret);
                }
                // Keep the original selection if a replacement fails.
                const auto generation = edit_generation;
                replace_selection("", 0);
                if (generation == edit_generation) {
                    anchor = previous;
                }
                return;
            }
            default:
                return;
        }
        caret = next;
        if (!event.shift) {
            anchor = caret;
        }
        ++edit_generation;
        refresh();
    }

    void ComboBox::Impl::edit_clipboard(unsigned key) noexcept {
        auto* clipboard = host.owner;
        const auto attachment = host.generation;
        const auto editing = edit_generation;
        if (key == 'V') {
            std::string pasted;
            if (clipboard->get_clipboard(pasted) != OK ||
                attachment != host.generation || editing != edit_generation ||
                !has_keyboard_focus() || !valid_utf8(pasted)) {
                return;
            }
            // The editable choice is one line. Match the Win32 paste rule.
            const auto end = std::find_if(
                pasted.begin(), pasted.end(),
                [](unsigned char byte) { return byte < 0x20 || byte == 0x7f; });
            if (end != pasted.begin()) {
                replace_selection(pasted.data(), static_cast<std::size_t>(
                                                     end - pasted.begin()));
            }
            return;
        }

        const auto first = std::min(caret, anchor);
        const auto last = std::max(caret, anchor);
        if (first == last) {
            return;
        }
        std::string selected;
        try {
            selected = edit_text.substr(first, last - first);
        } catch (...) {
            return;
        }
        if (clipboard->set_clipboard(selected) == OK && key == 'X' &&
            attachment == host.generation && editing == edit_generation &&
            has_keyboard_focus()) {
            replace_selection("", 0);
        }
    }
}  // namespace view_ferry
