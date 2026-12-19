// SPDX-License-Identifier: Apache-2.0

#include <string>

#include "main_windows_impl.hpp"

namespace view_ferry {
    namespace {
        ErrorCode utf8_to_wide(const std::string& value,
                               std::wstring& result) noexcept {
            if (value.empty()) {
                result.clear();
                return ErrorCode::SUCCESS;
            }
            const auto size = MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                static_cast<int>(value.size()), nullptr, 0);
            if (size <= 0) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            try {
                result.resize(static_cast<std::size_t>(size));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            if (MultiByteToWideChar(
                    CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                    static_cast<int>(value.size()), &result[0], size) != size) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            return ErrorCode::SUCCESS;
        }

        ErrorCode wide_to_utf8(const std::wstring& value,
                               std::string& result) noexcept {
            if (value.empty()) {
                result.clear();
                return ErrorCode::SUCCESS;
            }
            const auto size = WideCharToMultiByte(
                CP_UTF8, WC_ERR_INVALID_CHARS, value.data(),
                static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
            if (size <= 0) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            try {
                result.resize(static_cast<std::size_t>(size));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            if (WideCharToMultiByte(
                    CP_UTF8, WC_ERR_INVALID_CHARS, value.data(),
                    static_cast<int>(value.size()), &result[0], size, nullptr,
                    nullptr) != size) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            return ErrorCode::SUCCESS;
        }
    }  // namespace

    ErrorCode MainWindows::set_title(const std::string& title) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        std::string value;
        try {
            value = title;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::Command command(Impl::CommandType::SET_TITLE);
        command.input_text = &value;
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::title(std::string& result) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::QUERY_TITLE);
        command.output_text = &result;
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::Impl::handle_title(Command& command) noexcept {
        if (command.type == CommandType::SET_TITLE && !command.input_text) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (command.type == CommandType::QUERY_TITLE && !command.output_text) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (state != MainWindowsState::READY || !window) {
            return state == MainWindowsState::CLOSING
                       ? ErrorCode::WINDOW_CLOSING
                       : ErrorCode::INVALID_STATE;
        }
        if (command.type == CommandType::SET_TITLE) {
            std::wstring wide;
            const auto converted = utf8_to_wide(*command.input_text, wide);
            if (converted != ErrorCode::SUCCESS) {
                return converted;
            }
            return SetWindowTextW(window, wide.c_str())
                       ? ErrorCode::SUCCESS
                       : ErrorCode::WINDOW_OPERATION_FAILED;
        }

        const auto length = GetWindowTextLengthW(window);
        if (length < 0) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        std::wstring wide;
        try {
            wide.resize(static_cast<std::size_t>(length) + 1);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto actual_length = GetWindowTextW(
            window, &wide[0], static_cast<int>(wide.size()));
        if (actual_length == 0 && length > 0) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        wide.resize(static_cast<std::size_t>(actual_length));
        std::string utf8;
        const auto converted = wide_to_utf8(wide, utf8);
        if (converted != ErrorCode::SUCCESS) {
            return converted;
        }
        try {
            command.output_text->swap(utf8);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry

