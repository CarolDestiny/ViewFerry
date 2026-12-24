// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    ErrorCode MainWindows::Impl::handle_geometry(Command& command) noexcept {
        const auto ready = state == MainWindowsState::CLOSING
                               ? ErrorCode::WINDOW_CLOSING
                               : (state == MainWindowsState::READY && window
                                      ? ErrorCode::SUCCESS
                                      : ErrorCode::INVALID_STATE);
        if (ready != ErrorCode::SUCCESS) {
            return ready;
        }

        if (command.type == CommandType::SET_POSITION) {
            RECT rect = {};
            if (!GetWindowRect(window, &rect)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            return SetWindowPos(window, nullptr, command.x, command.y,
                                rect.right - rect.left, rect.bottom - rect.top,
                                SWP_NOZORDER | SWP_NOACTIVATE)
                       ? ErrorCode::SUCCESS
                       : ErrorCode::WINDOW_OPERATION_FAILED;
        }
        if (command.type == CommandType::QUERY_POSITION) {
            RECT rect = {};
            if (!GetWindowRect(window, &rect)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            command.x = rect.left;
            command.y = rect.top;
            return ErrorCode::SUCCESS;
        }
        if (command.type == CommandType::SET_SIZE) {
            RECT rect = {0, 0, static_cast<LONG>(command.width),
                         static_cast<LONG>(command.height)};
            const auto style =
                static_cast<DWORD>(GetWindowLongW(window, GWL_STYLE));
            const auto ex_style =
                static_cast<DWORD>(GetWindowLongW(window, GWL_EXSTYLE));
            if (!AdjustWindowRectEx(&rect, style, FALSE, ex_style)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            return SetWindowPos(window, nullptr, 0, 0, rect.right - rect.left,
                                rect.bottom - rect.top,
                                SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE)
                       ? ErrorCode::SUCCESS
                       : ErrorCode::WINDOW_OPERATION_FAILED;
        }
        if (command.type == CommandType::QUERY_SIZE) {
            RECT rect = {};
            if (!GetClientRect(window, &rect)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            command.width = static_cast<unsigned int>(rect.right - rect.left);
            command.height = static_cast<unsigned int>(rect.bottom - rect.top);
            return ErrorCode::SUCCESS;
        }
        return ErrorCode::INVALID_STATE;
    }
}  // namespace view_ferry
