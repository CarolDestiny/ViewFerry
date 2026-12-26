// SPDX-License-Identifier: Apache-2.0

#ifdef _WIN32
#include <windows.h>
#endif

#include "text_edit_impl.hpp"

namespace view_ferry {
#ifdef _WIN32
    namespace {
        bool system_modifier_down() noexcept {
            return (GetKeyState(VK_MENU) & 0x8000) != 0 ||
                   (GetKeyState(VK_LWIN) & 0x8000) != 0 ||
                   (GetKeyState(VK_RWIN) & 0x8000) != 0;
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
        refresh();
        notification.ready = changed;
    }

    void TextEdit::on_key_down(const KeyEvent& event) noexcept {
#ifdef _WIN32
        if (impl_->cancelling_native_preedit) {
            return;
        }
        if (event.key == VK_RETURN || event.key == VK_ESCAPE) {
            const auto window = impl_->host.window;
            if (window && !event.repeat && !event.shift && !event.control &&
                !system_modifier_down() && GetFocus() == window &&
                !impl_->composition_active && !impl_->has_native_preedit()) {
                if (event.key == VK_RETURN) {
                    on_submit();
                } else {
                    on_cancel();
                }
            }
            return;
        }
        const bool undo = event.key == 'Z' || event.key == 'z';
        const bool redo = event.key == 'Y' || event.key == 'y';
        if (event.control && !event.repeat && (undo || redo)) {
            Impl::EditNotification notification;
            (void)impl_->move_history(redo, &notification);
            impl_->notify_text_edited(notification);
            return;
        }
        if (event.key != VK_BACK && event.key != VK_DELETE &&
            event.key != VK_LEFT && event.key != VK_RIGHT) {
            return;
        }
        if (event.repeat && event.key != VK_LEFT && event.key != VK_RIGHT) {
            return;
        }
        impl_->discard_composition();
        if (event.key == VK_LEFT || event.key == VK_RIGHT) {
            if (event.shift) {
                if (!impl_->selection_extending) {
                    impl_->selection_anchor = impl_->selection_start;
                    impl_->selection_extending = true;
                    impl_->selection_reversed = false;
                }
                std::size_t caret = impl_->selection_reversed
                                        ? impl_->selection_start
                                        : impl_->selection_end;
                if (event.key == VK_LEFT) {
                    if (caret > 0) {
                        --caret;
                    }
                } else {
                    const auto current = impl_->value_byte_offset(caret);
                    const auto next = impl_->value_byte_offset(caret + 1);
                    if (next != current) {
                        ++caret;
                    }
                }
                if (caret < impl_->selection_anchor) {
                    impl_->selection_start = caret;
                    impl_->selection_end = impl_->selection_anchor;
                    impl_->selection_reversed = true;
                } else {
                    impl_->selection_start = impl_->selection_anchor;
                    impl_->selection_end = caret;
                    impl_->selection_reversed = false;
                }
            } else {
                if (event.key == VK_LEFT) {
                    if (impl_->selection_start != impl_->selection_end) {
                        impl_->selection_end = impl_->selection_start;
                    } else if (impl_->selection_start > 0) {
                        --impl_->selection_start;
                        impl_->selection_end = impl_->selection_start;
                    }
                } else if (impl_->selection_start != impl_->selection_end) {
                    impl_->selection_start = impl_->selection_end;
                } else {
                    const auto caret =
                        impl_->value_byte_offset(impl_->selection_start);
                    const auto next =
                        impl_->value_byte_offset(impl_->selection_start + 1);
                    if (next != caret) {
                        ++impl_->selection_start;
                        impl_->selection_end = impl_->selection_start;
                    }
                }
                impl_->selection_anchor = impl_->selection_start;
                impl_->selection_extending = false;
                impl_->selection_reversed = false;
            }
            impl_->refresh();
            return;
        }
        auto caret = impl_->selection_start;
        auto start = impl_->value_byte_offset(caret);
        auto end = impl_->value_byte_offset(impl_->selection_end);
        if (start == end) {
            if (event.key == VK_BACK) {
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
#ifdef _WIN32
        if (impl_->cancelling_native_preedit || event.code_point < 0x20u ||
            event.code_point == 0x7fu || event.code_point > 0x10ffffu ||
            (event.code_point >= 0xd800u && event.code_point <= 0xdfffu)) {
            return;
        }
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
