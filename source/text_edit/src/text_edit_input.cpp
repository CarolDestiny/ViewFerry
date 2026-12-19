// SPDX-License-Identifier: Apache-2.0

#ifdef _WIN32
#include <windows.h>
#endif

#include "text_edit_impl.hpp"

namespace view_ferry {
    namespace {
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

        std::size_t byte_offset(const std::string& value,
                                std::size_t code_point) noexcept {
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

        bool replace_range(std::string& value, std::size_t start,
                           std::size_t end,
                           const std::string& replacement) noexcept {
            std::string next;
            try {
                next.reserve(value.size() - (end - start) + replacement.size());
                next.append(value, 0, start);
                next.append(replacement);
                next.append(value, end, std::string::npos);
            } catch (...) {
                return false;
            }
            value.swap(next);
            return true;
        }
    }  // namespace

    void TextEdit::on_key_down(const KeyEvent& event) noexcept {
#ifdef _WIN32
        if (event.control && !event.repeat &&
            (event.key == 'Z' || event.key == 'z')) {
            impl_->move_history(false);
            return;
        }
        if (event.control && !event.repeat &&
            (event.key == 'Y' || event.key == 'y')) {
            impl_->move_history(true);
            return;
        }
        impl_->composition.clear();
        impl_->composition_active = false;
        if (event.key != VK_BACK && event.key != VK_DELETE &&
            event.key != VK_LEFT && event.key != VK_RIGHT) {
            return;
        }
        if (event.repeat && event.key != VK_LEFT && event.key != VK_RIGHT) {
            return;
        }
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
                    const auto current = byte_offset(impl_->value, caret);
                    const auto next = byte_offset(impl_->value, caret + 1);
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
                        byte_offset(impl_->value, impl_->selection_start);
                    const auto next =
                        byte_offset(impl_->value, impl_->selection_start + 1);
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
        if (impl_->selection_start != impl_->selection_end) {
            const auto start =
                byte_offset(impl_->value, impl_->selection_start);
            const auto end = byte_offset(impl_->value, impl_->selection_end);
            impl_->record_history();
            impl_->value.erase(start, end - start);
            impl_->selection_end = impl_->selection_start;
            impl_->selection_anchor = impl_->selection_start;
            impl_->selection_extending = false;
            impl_->selection_reversed = false;
            impl_->refresh();
            (void)impl_->publish_text();
            return;
        }
        const auto caret = byte_offset(impl_->value, impl_->selection_start);
        if (event.key == VK_BACK) {
            if (impl_->selection_start == 0 || impl_->value.empty()) {
                return;
            }
            std::size_t start = caret - 1;
            while (start > 0 &&
                   (static_cast<unsigned char>(impl_->value[start]) & 0xc0u) ==
                       0x80u) {
                --start;
            }
            impl_->record_history();
            impl_->value.erase(start, caret - start);
            --impl_->selection_start;
            impl_->selection_end = impl_->selection_start;
        } else {
            const auto next =
                byte_offset(impl_->value, impl_->selection_start + 1);
            if (next == caret) {
                return;
            }
            impl_->record_history();
            impl_->value.erase(caret, next - caret);
        }
        impl_->selection_end = impl_->selection_start;
        impl_->selection_anchor = impl_->selection_start;
        impl_->selection_extending = false;
        impl_->selection_reversed = false;
        impl_->refresh();
        (void)impl_->publish_text();
#else
        (void)event;
#endif
    }

    void TextEdit::on_text_input(const TextInputEvent& event) noexcept {
#ifdef _WIN32
        impl_->composition.clear();
        impl_->composition_active = false;
        if (event.code_point < 0x20u || event.code_point == 0x7fu ||
            event.code_point > 0x10ffffu ||
            (event.code_point >= 0xd800u && event.code_point <= 0xdfffu)) {
            return;
        }
        std::string replacement;
        if (!append_utf8(replacement, event.code_point)) {
            return;
        }
        const auto start = byte_offset(impl_->value, impl_->selection_start);
        const auto end = byte_offset(impl_->value, impl_->selection_end);
        impl_->record_history();
        if (replace_range(impl_->value, start, end, replacement)) {
            ++impl_->selection_start;
            impl_->selection_end = impl_->selection_start;
            impl_->selection_anchor = impl_->selection_start;
            impl_->selection_extending = false;
            impl_->selection_reversed = false;
            impl_->refresh();
            (void)impl_->publish_text();
        }
#else
        (void)event;
#endif
    }
}  // namespace view_ferry
