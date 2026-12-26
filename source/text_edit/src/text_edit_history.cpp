// SPDX-License-Identifier: Apache-2.0

#include <utility>

#include "text_edit_impl.hpp"

namespace view_ferry {
    void TextEdit::Impl::record_history() noexcept {
        try {
            HistoryEntry entry;
            entry.value = value;
            entry.selection_start = selection_start;
            entry.selection_end = selection_end;
            undo_stack.push_back(std::move(entry));
            redo_stack.clear();
        } catch (...) {
            // The edit remains valid when history allocation is unavailable.
        }
    }

    ErrorCode TextEdit::Impl::move_history(
        bool redo, EditNotification* notification) noexcept {
        auto& source = redo ? redo_stack : undo_stack;
        auto& destination = redo ? undo_stack : redo_stack;
        if (source.empty()) {
            return ErrorCode::INVALID_STATE;
        }
        const bool changed = value != source.back().value;
        try {
            if (changed && notification) {
                notification->text = source.back().value;
            }
            HistoryEntry current;
            current.value = value;
            current.selection_start = selection_start;
            current.selection_end = selection_end;
            destination.push_back(std::move(current));
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (changed) {
            const auto status = publish_text(source.back().value);
            if (status != ErrorCode::SUCCESS) {
                destination.pop_back();
                return status;
            }
        }
        HistoryEntry target = std::move(source.back());
        source.pop_back();
        value.swap(target.value);
        selection_start = target.selection_start;
        selection_end = target.selection_end;
        selection_anchor = selection_start;
        selection_extending = false;
        selection_reversed = false;
        discard_composition();
        refresh();
        if (notification) {
            notification->ready = changed;
        }
        return ErrorCode::SUCCESS;
    }

    struct TextEdit::Impl::HistoryRequest final
        : control_detail::ExtensionRequest {
        explicit HistoryRequest(Impl& state, bool redo) noexcept
            : state(state), redo(redo) {}

        Impl& state;
        const bool redo;

        ErrorCode apply() noexcept override { return state.move_history(redo); }
    };

    ErrorCode TextEdit::undo() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::HistoryRequest request(*impl_, false);
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode TextEdit::redo() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::HistoryRequest request(*impl_, true);
        return control_detail::Backend::run(&impl_->host, request);
    }
}  // namespace view_ferry
