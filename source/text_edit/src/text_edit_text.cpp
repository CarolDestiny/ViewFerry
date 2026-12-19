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
        explicit TextRequest(Impl& state) noexcept : state(state) {}

        Impl& state;
        std::string value;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (write) {
                if (!valid_utf8(value)) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                if (state.value != value) {
                    state.record_history();
                }
                state.value.swap(value);
                state.composition.clear();
                state.composition_active = false;
                state.selection_start = state.selection_end =
                    code_point_count(state.value);
                state.selection_anchor = state.selection_start;
                state.selection_extending = false;
                state.selection_reversed = false;
                state.refresh();
                return state.publish_text();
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
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::TextRequest request(*impl_);
        request.write = true;
        try {
            request.value = text;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return control_detail::Backend::run(&impl_->host, request);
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
                state.composition.clear();
                state.composition_active = false;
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
