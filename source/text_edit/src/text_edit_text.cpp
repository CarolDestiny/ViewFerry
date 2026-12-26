// SPDX-License-Identifier: Apache-2.0

#include <cstddef>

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
    }  // namespace

    struct TextEdit::Impl::TextRequest final
        : control_detail::ExtensionRequest {
        enum class Operation { READ, SET, SET_IF_CHANGED, RESET };

        explicit TextRequest(Impl& state,
                             Operation operation = Operation::READ) noexcept
            : state(state), operation(operation) {}

        static ErrorCode set(Impl* state, const std::string& text,
                             Operation operation) noexcept {
            if (!state) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            TextRequest request(*state, operation);
            try {
                request.value = text;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            return control_detail::Backend::run(&state->host, request);
        }

        Impl& state;
        const Operation operation;
        std::string value;

        ErrorCode apply() noexcept override {
            if (operation != Operation::READ) {
                const bool changed = state.value != value;
                if (operation == Operation::SET_IF_CHANGED && !changed) {
                    return ErrorCode::SUCCESS;
                }
                if (!valid_utf8(value)) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                const bool reset = operation == Operation::RESET;
                if (reset) {
#ifdef _WIN32
                    const auto cancellation = state.cancel_native_preedit();
                    if (cancellation != ErrorCode::SUCCESS) {
                        return cancellation;
                    }
#endif
                    // Publish before dropping the previous editing session.
                    if (changed) {
                        const auto status = state.publish_text(value);
                        if (status != ErrorCode::SUCCESS) {
                            return status;
                        }
                    }
                    state.undo_stack.clear();
                    state.redo_stack.clear();
                } else if (changed) {
                    state.record_history();
                }
                if (changed) {
                    state.value.swap(value);
                }
                state.discard_composition();
                state.selection_start = state.selection_end =
                    code_point_count(state.value);
                state.selection_anchor = state.selection_start;
                state.selection_extending = false;
                state.selection_reversed = false;
                state.refresh();
                return changed && !reset ? state.publish_text()
                                         : ErrorCode::SUCCESS;
            }
            try {
                value = state.value;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            return ErrorCode::SUCCESS;
        }
    };

    ErrorCode TextEdit::set_text(const std::string& text) noexcept {
        using Request = Impl::TextRequest;
        return Request::set(impl_, text, Request::Operation::SET);
    }

    ErrorCode TextEdit::set_text_if_changed(const std::string& text) noexcept {
        using Request = Impl::TextRequest;
        return Request::set(impl_, text, Request::Operation::SET_IF_CHANGED);
    }

    ErrorCode TextEdit::reset_text(const std::string& text) noexcept {
        using Request = Impl::TextRequest;
        return Request::set(impl_, text, Request::Operation::RESET);
    }

    ErrorCode TextEdit::text(std::string& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::TextRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result.swap(request.value);
        }
        return status;
    }

    struct TextEdit::Impl::SelectionRequest final
        : control_detail::ExtensionRequest {
        explicit SelectionRequest(Impl& state) noexcept : state(state) {}

        Impl& state;
        std::size_t start = 0;
        std::size_t end = 0;
        bool write = false;

        ErrorCode apply() noexcept override {
            const auto count = code_point_count(state.value);
            if (write) {
                if (start > end || end > count) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                state.selection_start = start;
                state.selection_end = end;
                state.selection_anchor = start;
                state.selection_extending = start != end;
                state.selection_reversed = false;
                state.discard_composition();
                state.refresh();
                return ErrorCode::SUCCESS;
            }
            start = state.selection_start;
            end = state.selection_end;
            return ErrorCode::SUCCESS;
        }
    };

    ErrorCode TextEdit::set_selection(std::size_t start,
                                      std::size_t end) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::SelectionRequest request(*impl_);
        request.write = true;
        request.start = start;
        request.end = end;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode TextEdit::selection(std::size_t& start,
                                  std::size_t& end) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::SelectionRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            start = request.start;
            end = request.end;
        }
        return status;
    }
}  // namespace view_ferry
