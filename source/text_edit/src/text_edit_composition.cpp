// SPDX-License-Identifier: Apache-2.0

#include "text_edit_impl.hpp"

namespace view_ferry {
    namespace {
        bool valid_utf8(const std::string& text) noexcept {
            unsigned remaining = 0;
            unsigned low = 0x80;
            unsigned high = 0xbf;
            for (unsigned char c : text) {
                if (remaining) {
                    if (c < low || c > high) {
                        return false;
                    }
                    --remaining;
                    low = 0x80;
                    high = 0xbf;
                } else if (c < 0x80) {
                    continue;
                } else if (c < 0xc2 || c > 0xf4) {
                    return false;
                } else {
                    remaining = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
                    low = c == 0xe0 ? 0xa0 : c == 0xf0 ? 0x90 : 0x80;
                    high = c == 0xed ? 0x9f : c == 0xf4 ? 0x8f : 0xbf;
                }
            }
            return remaining == 0;
        }

        std::size_t code_point_count(const std::string& text) noexcept {
            std::size_t count = 0;
            for (unsigned char byte : text) {
                if ((byte & 0xc0u) != 0x80u) {
                    ++count;
                }
            }
            return count;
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

    void TextEdit::on_text_composition(
        const TextCompositionEvent& event) noexcept {
        if (event.phase == TextCompositionPhase::CANCEL) {
            if (impl_->composition_active || !impl_->composition.empty()) {
                impl_->composition.clear();
                impl_->composition_active = false;
                impl_->refresh();
            }
            return;
        }
        if (!valid_utf8(event.text)) {
            return;
        }
        if (event.phase == TextCompositionPhase::UPDATE) {
            try {
                impl_->composition = event.text;
                impl_->composition_active = true;
            } catch (...) {
                return;
            }
            impl_->refresh();
            return;
        }

        const auto start = byte_offset(impl_->value, impl_->selection_start);
        const auto end = byte_offset(impl_->value, impl_->selection_end);
        impl_->record_history();
        if (!replace_range(impl_->value, start, end, event.text)) {
            return;
        }
        impl_->selection_start += code_point_count(event.text);
        impl_->selection_end = impl_->selection_start;
        impl_->selection_anchor = impl_->selection_start;
        impl_->selection_extending = false;
        impl_->selection_reversed = false;
        impl_->composition.clear();
        impl_->composition_active = false;
        impl_->refresh();
        (void)impl_->publish_text();
    }

    void TextEdit::on_cancel_interaction() noexcept {
        if (impl_->composition_active || !impl_->composition.empty()) {
            impl_->composition.clear();
            impl_->composition_active = false;
            impl_->refresh();
        }
    }
}  // namespace view_ferry
