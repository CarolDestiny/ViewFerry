// SPDX-License-Identifier: Apache-2.0

#include <algorithm>

#include "combo_box_impl.hpp"

#if defined(_WIN32) || defined(VIEW_FERRY_X11)
namespace view_ferry {
    ErrorCode ComboBox::Impl::select_from_input(
        std::size_t next_index) noexcept {
        const auto previous = index;
        const auto result = select(next_index);
        if (result == ErrorCode::SUCCESS && previous != index) {
            owner.on_selection_edited(index);
        }
        return result;
    }

    void ComboBox::Impl::select_relative(bool forward) noexcept {
        if (values.empty()) {
            return;
        }
        const auto last = values.size() - 1;
        auto next = index == NO_SELECTION ? (forward ? last : 0) : index;
        for (std::size_t checked = 0; checked < values.size(); ++checked) {
            if (forward) {
                next = next == last ? 0 : next + 1;
            } else {
                next = next == 0 ? last : next - 1;
            }
            if (available(next)) {
                (void)select_from_input(next);
                return;
            }
        }
    }

    void ComboBox::Impl::replace_selection(const char* data,
                                           std::size_t length) noexcept {
        const auto first = (std::min)(anchor, caret);
        const auto last = (std::max)(anchor, caret);
        if (first == last && length == 0) {
            return;
        }
        std::string updated;
        std::string committed;
        try {
            updated = edit_text;
            updated.replace(first, last - first, data, length);
            // A callback can replace the text synchronously. Keep a stable
            // copy and finish all allocations before committing the edit.
            if (updated != edit_text) {
                committed = updated;
            }
        } catch (...) {
            return;
        }
        const bool changed = updated != edit_text;
        if (set_edit_text(updated, first + length) == ErrorCode::SUCCESS &&
            changed) {
            owner.on_text_edited(committed);
        }
    }

}  // namespace view_ferry
#endif
