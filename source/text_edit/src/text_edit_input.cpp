// SPDX-License-Identifier: Apache-2.0

#ifdef _WIN32
#include <windows.h>
#elif defined(VIEW_FERRY_X11)
#include <X11/keysym.h>
#endif

#include "text_edit_impl.hpp"

namespace view_ferry {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
    namespace {
#ifdef _WIN32
        constexpr auto KEY_RETURN = VK_RETURN;
        constexpr auto KEY_ESCAPE = VK_ESCAPE;
        constexpr auto KEY_HOME = VK_HOME;
        constexpr auto KEY_END = VK_END;
        constexpr auto KEY_LEFT = VK_LEFT;
        constexpr auto KEY_RIGHT = VK_RIGHT;
        constexpr auto KEY_BACKSPACE = VK_BACK;
        constexpr auto KEY_DELETE = VK_DELETE;

        bool system_modifier_down() noexcept {
            return (GetKeyState(VK_MENU) & 0x8000) != 0 ||
                   (GetKeyState(VK_LWIN) & 0x8000) != 0 ||
                   (GetKeyState(VK_RWIN) & 0x8000) != 0;
        }
#else
        constexpr unsigned KEY_RETURN = 13;
        constexpr auto KEY_ESCAPE = XK_Escape;
        constexpr auto KEY_HOME = XK_Home;
        constexpr auto KEY_END = XK_End;
        constexpr auto KEY_LEFT = XK_Left;
        constexpr auto KEY_RIGHT = XK_Right;
        constexpr auto KEY_BACKSPACE = XK_BackSpace;
        constexpr auto KEY_DELETE = XK_Delete;
#endif

        unsigned edit_key(unsigned key) noexcept {
#ifdef VIEW_FERRY_X11
            switch (key) {
                case XK_Return:
                case XK_KP_Enter:
                    return KEY_RETURN;
                case XK_KP_Home:
                    return KEY_HOME;
                case XK_KP_End:
                    return KEY_END;
                case XK_KP_Left:
                    return KEY_LEFT;
                case XK_KP_Right:
                    return KEY_RIGHT;
                case XK_KP_Delete:
                    return KEY_DELETE;
            }
            if (key >= 'a' && key <= 'z') {
                return key - 'a' + 'A';
            }
#endif
            return key;
        }

        bool append_utf8(std::string& value,
                         std::uint32_t code_point) noexcept {
            char encoded[4] = {};
            std::size_t count = 0;
            if (code_point <= 0x7fu) {
                encoded[0] = static_cast<char>(code_point);
                count = 1;
            } else if (code_point <= 0x7ffu) {
                encoded[0] = static_cast<char>(0xc0u | (code_point >> 6));
                encoded[1] = static_cast<char>(0x80u | (code_point & 0x3fu));
                count = 2;
            } else if (code_point <= 0xffffu) {
                encoded[0] = static_cast<char>(0xe0u | (code_point >> 12));
                encoded[1] =
                    static_cast<char>(0x80u | ((code_point >> 6) & 0x3fu));
                encoded[2] = static_cast<char>(0x80u | (code_point & 0x3fu));
                count = 3;
            } else if (code_point <= 0x10ffffu) {
                encoded[0] = static_cast<char>(0xf0u | (code_point >> 18));
                encoded[1] =
                    static_cast<char>(0x80u | ((code_point >> 12) & 0x3fu));
                encoded[2] =
                    static_cast<char>(0x80u | ((code_point >> 6) & 0x3fu));
                encoded[3] = static_cast<char>(0x80u | (code_point & 0x3fu));
                count = 4;
            } else {
                return false;
            }
            try {
                value.append(encoded, count);
            } catch (...) {
                return false;
            }
            return true;
        }
    }  // namespace
#endif

    std::size_t TextEdit::Impl::value_byte_offset(
        std::size_t code_point) const noexcept {
        std::size_t count = 0;
        std::size_t offset = 0;
        while (offset < value.size() && count < code_point) {
            ++offset;
            while (offset < value.size() &&
                   (static_cast<unsigned char>(value[offset]) & 0xc0u) ==
                       0x80u) {
                ++offset;
            }
            ++count;
        }
        return offset;
    }

    void TextEdit::Impl::replace_local_text(
        std::size_t start, std::size_t end, const std::string& replacement,
        std::size_t caret, EditNotification& notification) noexcept {
        const bool changed =
            value.compare(start, end - start, replacement) != 0;
        if (changed) {
            std::string next;
            try {
                next.reserve(value.size() - (end - start) + replacement.size());
                next.append(value, 0, start);
                next.append(replacement);
                next.append(value, end, std::string::npos);
                notification.text = next;
            } catch (...) {
                return;
            }
            // No mutation or application callback can interleave these
            // operations on the owning UI thread.
            if (publish_text(next) != ErrorCode::SUCCESS) {
                return;
            }
            record_history();
            value.swap(next);
        }
        selection_start = selection_end = selection_anchor = caret;
        selection_extending = false;
        selection_reversed = false;
        composition.clear();
        composition_active = false;
#ifdef VIEW_FERRY_X11
        ++edit_generation;
#endif
        refresh();
        notification.ready = changed;
    }

    void TextEdit::Impl::move_caret(std::size_t caret, bool extend) noexcept {
        const auto anchor =
            extend ? (selection_extending ? selection_anchor : selection_start)
                   : caret;
        set_selection_range(anchor, caret, extend);
        discard_composition();
        refresh();
    }

    void TextEdit::on_key_down(const KeyEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (!impl_) {
            return;
        }
#ifdef _WIN32
        if (impl_->cancelling_native_preedit) {
            return;
        }
#endif
        const auto key = edit_key(event.key);
        const auto allow_action = [&]() noexcept {
#ifdef _WIN32
            const auto window = impl_->host.window;
            return window && GetFocus() == window && !system_modifier_down() &&
                   !impl_->composition_active && !impl_->has_native_preedit();
#else
            const auto& host = impl_->host;
            return host.owner && host.owner->focused(host) &&
                   !impl_->composition_active;
#endif
        };
        if (key == KEY_RETURN || key == KEY_ESCAPE) {
            if (!event.repeat && !event.shift && !event.control &&
                allow_action()) {
                if (key == KEY_RETURN) {
                    on_submit();
                } else {
                    on_cancel();
                }
            }
            return;
        }
        const bool select_all_key = event.control && key == 'A';
        const bool boundary_key = key == KEY_HOME || key == KEY_END;
        if (select_all_key || boundary_key) {
            if (select_all_key && (event.shift || event.repeat)) {
                return;
            }
            // Let the input method keep the selection while it composes.
            if (!allow_action()) {
                return;
            }
            if (select_all_key) {
                impl_->select_all();
            } else {
                const auto caret = key == KEY_HOME ? 0 : impl_->text_length();
                impl_->move_caret(caret, event.shift);
            }
            return;
        }
        const bool undo = key == 'Z';
        const bool redo = key == 'Y';
        if (event.control && !event.repeat && (undo || redo)) {
            Impl::EditNotification notification;
            (void)impl_->move_history(redo, &notification);
            impl_->notify_text_edited(notification);
            return;
        }
#ifdef VIEW_FERRY_X11
        if (event.control && !event.repeat &&
            (key == 'C' || key == 'X' || key == 'V')) {
            if (allow_action()) {
                impl_->edit_clipboard(key);
            }
            return;
        }
#endif
        if (key != KEY_BACKSPACE && key != KEY_DELETE && key != KEY_LEFT &&
            key != KEY_RIGHT) {
            return;
        }
        if (event.repeat && key != KEY_LEFT && key != KEY_RIGHT) {
            return;
        }
        if (key == KEY_LEFT || key == KEY_RIGHT) {
            const bool left = key == KEY_LEFT;
            auto caret = impl_->selection_reversed ? impl_->selection_start
                                                   : impl_->selection_end;
            if (!event.shift &&
                impl_->selection_start != impl_->selection_end) {
                caret = left ? impl_->selection_start : impl_->selection_end;
            } else if (left) {
                if (caret > 0) {
                    --caret;
                }
            } else if (impl_->value_byte_offset(caret) < impl_->value.size()) {
                ++caret;
            }
            impl_->move_caret(caret, event.shift);
            return;
        }
        impl_->discard_composition();
        auto caret = impl_->selection_start;
        auto start = impl_->value_byte_offset(caret);
        auto end = impl_->value_byte_offset(impl_->selection_end);
        if (start == end) {
            if (key == KEY_BACKSPACE) {
                if (caret == 0) {
                    return;
                }
                start = impl_->value_byte_offset(--caret);
            } else {
                end = impl_->value_byte_offset(caret + 1);
                if (end == start) {
                    return;
                }
            }
        }
        Impl::EditNotification notification;
        impl_->replace_local_text(start, end, {}, caret, notification);
        impl_->notify_text_edited(notification);
#else
        (void)event;
#endif
    }

    void TextEdit::on_text_input(const TextInputEvent& event) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (!impl_ || event.code_point < 0x20u || event.code_point == 0x7fu ||
            event.code_point > 0x10ffffu ||
            (event.code_point >= 0xd800u && event.code_point <= 0xdfffu)) {
            return;
        }
#ifdef _WIN32
        if (impl_->cancelling_native_preedit) {
            return;
        }
#endif
        impl_->discard_composition();
        Impl::EditNotification notification;
        {
            std::string replacement;
            if (!append_utf8(replacement, event.code_point)) {
                return;
            }
            const auto start = impl_->value_byte_offset(impl_->selection_start);
            const auto end = impl_->value_byte_offset(impl_->selection_end);
            impl_->replace_local_text(start, end, replacement,
                                      impl_->selection_start + 1, notification);
        }
        impl_->notify_text_edited(notification);
#else
        (void)event;
#endif
    }
}  // namespace view_ferry
