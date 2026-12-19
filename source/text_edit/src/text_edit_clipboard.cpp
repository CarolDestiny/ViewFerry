// SPDX-License-Identifier: Apache-2.0

#ifdef _WIN32
#include <windows.h>
#endif

#include <climits>
#include <cstddef>
#include <cstring>
#include <cwchar>
#include <string>

#include "text_edit_impl.hpp"

namespace view_ferry {
    namespace {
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

        std::size_t code_point_count(const std::string& value) noexcept {
            std::size_t count = 0;
            for (unsigned char byte : value) {
                if ((byte & 0xc0u) != 0x80u) {
                    ++count;
                }
            }
            return count;
        }

#ifdef _WIN32
        ErrorCode utf8_to_wide(const std::string& value, std::size_t start,
                               std::size_t end, std::wstring& result) noexcept {
            if (end < start || end > value.size() ||
                end - start > static_cast<std::size_t>(INT_MAX)) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            const auto count = MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, value.data() + start,
                static_cast<int>(end - start), nullptr, 0);
            if (count < 0) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            try {
                result.resize(static_cast<std::size_t>(count));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            if (count > 0 && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                                 value.data() + start,
                                                 static_cast<int>(end - start),
                                                 &result[0], count) != count) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            return ErrorCode::SUCCESS;
        }

        ErrorCode wide_to_utf8(const wchar_t* value, std::size_t length,
                               std::string& result) noexcept {
            if (length > static_cast<std::size_t>(INT_MAX)) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            const auto count = WideCharToMultiByte(
                CP_UTF8, WC_ERR_INVALID_CHARS, value, static_cast<int>(length),
                nullptr, 0, nullptr, nullptr);
            if (count <= 0) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            try {
                result.resize(static_cast<std::size_t>(count));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            return WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value,
                                       static_cast<int>(length), &result[0],
                                       count, nullptr, nullptr) == count
                       ? ErrorCode::SUCCESS
                       : ErrorCode::WINDOW_OPERATION_FAILED;
        }

        ErrorCode set_clipboard_text(HWND owner,
                                     const std::wstring& value) noexcept {
            if (!OpenClipboard(owner)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            const auto bytes = (value.size() + 1) * sizeof(wchar_t);
            HGLOBAL storage = GlobalAlloc(GMEM_MOVEABLE, bytes);
            if (!storage) {
                CloseClipboard();
                return ErrorCode::OUT_OF_MEMORY;
            }
            auto* target = static_cast<wchar_t*>(GlobalLock(storage));
            if (!target) {
                GlobalFree(storage);
                CloseClipboard();
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            std::memcpy(target, value.c_str(), bytes);
            GlobalUnlock(storage);
            if (!EmptyClipboard() ||
                !SetClipboardData(CF_UNICODETEXT, storage)) {
                GlobalFree(storage);
                CloseClipboard();
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            CloseClipboard();
            return ErrorCode::SUCCESS;
        }
#endif
    }  // namespace

    struct TextEdit::Impl::ClipboardRequest final
        : control_detail::ExtensionRequest {
        enum class Operation { COPY, CUT, PASTE };

        ClipboardRequest(Impl& state, Operation operation) noexcept
            : state(state), operation(operation) {}

        Impl& state;
        const Operation operation;

        ErrorCode apply() noexcept override {
#ifdef _WIN32
            if (!state.host.window) {
                return ErrorCode::INVALID_STATE;
            }
            if (operation == Operation::PASTE) {
                if (!OpenClipboard(state.host.window)) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                auto* source = static_cast<const wchar_t*>(
                    GetClipboardData(CF_UNICODETEXT));
                if (!source) {
                    CloseClipboard();
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                const auto length = std::wcslen(source);
                std::string value;
                const auto converted = wide_to_utf8(source, length, value);
                CloseClipboard();
                if (converted != ErrorCode::SUCCESS) {
                    return converted;
                }
                const auto start =
                    byte_offset(state.value, state.selection_start);
                const auto end = byte_offset(state.value, state.selection_end);
                std::string next;
                try {
                    next.reserve(state.value.size() - (end - start) +
                                 value.size());
                    next.append(state.value, 0, start);
                    next.append(value);
                    next.append(state.value, end, std::string::npos);
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                state.record_history();
                state.value.swap(next);
                state.selection_start += code_point_count(value);
                state.selection_end = state.selection_start;
                state.selection_anchor = state.selection_start;
                state.selection_extending = false;
                state.selection_reversed = false;
                state.refresh();
                (void)state.publish_text();
                return ErrorCode::SUCCESS;
            }
            if (state.selection_start == state.selection_end) {
                return ErrorCode::SUCCESS;
            }
            const auto start = byte_offset(state.value, state.selection_start);
            const auto end = byte_offset(state.value, state.selection_end);
            std::wstring selected;
            const auto converted =
                utf8_to_wide(state.value, start, end, selected);
            if (converted != ErrorCode::SUCCESS) {
                return converted;
            }
            const auto copied = set_clipboard_text(state.host.window, selected);
            if (copied != ErrorCode::SUCCESS || operation == Operation::COPY) {
                return copied;
            }
            state.record_history();
            state.value.erase(start, end - start);
            state.selection_end = state.selection_start;
            state.selection_anchor = state.selection_start;
            state.selection_extending = false;
            state.selection_reversed = false;
            state.refresh();
            (void)state.publish_text();
            return ErrorCode::SUCCESS;
#else
            (void)operation;
            return ErrorCode::INVALID_STATE;
#endif
        }
    };

    ErrorCode TextEdit::copy_selection() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ClipboardRequest request(*impl_,
                                       Impl::ClipboardRequest::Operation::COPY);
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode TextEdit::cut_selection() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ClipboardRequest request(*impl_,
                                       Impl::ClipboardRequest::Operation::CUT);
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode TextEdit::paste() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ClipboardRequest request(
            *impl_, Impl::ClipboardRequest::Operation::PASTE);
        return control_detail::Backend::run(&impl_->host, request);
    }
}  // namespace view_ferry
