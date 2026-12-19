// SPDX-License-Identifier: Apache-2.0

#ifdef _WIN32
#include <windows.h>
#endif

#include "text_edit_impl.hpp"

namespace view_ferry {
    namespace {
        bool append_utf8(std::string& value, std::uint32_t code_point) noexcept {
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
                encoded[1] = static_cast<char>(0x80u | ((code_point >> 6) & 0x3fu));
                encoded[2] = static_cast<char>(0x80u | (code_point & 0x3fu));
                count = 3;
            } else if (code_point <= 0x10ffffu) {
                encoded[0] = static_cast<char>(0xf0u | (code_point >> 18));
                encoded[1] = static_cast<char>(0x80u | ((code_point >> 12) & 0x3fu));
                encoded[2] = static_cast<char>(0x80u | ((code_point >> 6) & 0x3fu));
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

        void erase_last_code_point(std::string& value) noexcept {
            if (value.empty()) {
                return;
            }
            std::size_t start = value.size() - 1;
            while (start > 0 &&
                   (static_cast<unsigned char>(value[start]) & 0xc0u) == 0x80u) {
                --start;
            }
            value.erase(start);
        }
    }  // namespace

    void TextEdit::on_key_down(const KeyEvent& event) noexcept {
#ifdef _WIN32
        if (event.repeat || event.key != VK_BACK || !impl_->caret_at_end ||
            impl_->value.empty()) {
            return;
        }
        erase_last_code_point(impl_->value);
        impl_->refresh();
#else
        (void)event;
#endif
    }

    void TextEdit::on_text_input(const TextInputEvent& event) noexcept {
#ifdef _WIN32
        if (event.code_point < 0x20u || event.code_point == 0x7fu ||
            event.code_point > 0x10ffffu ||
            (event.code_point >= 0xd800u && event.code_point <= 0xdfffu) ||
            !impl_->caret_at_end) {
            return;
        }
        if (append_utf8(impl_->value, event.code_point)) {
            impl_->refresh();
        }
#else
        (void)event;
#endif
    }
}  // namespace view_ferry
