// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    ErrorCode MainWindows::close() noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::NEED_CLOSE_WINDOW);
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::Impl::handle_close_window() noexcept {
        if (state == MainWindowsState::CLOSING ||
            state == MainWindowsState::STOPPED) {
            return ErrorCode::WINDOW_CLOSING;
        }
        if (state != MainWindowsState::READY || !window) {
            return ErrorCode::INVALID_STATE;
        }
        if (active) {
            return ErrorCode::INVALID_STATE;
        }
        state = MainWindowsState::CLOSING;
        if (!DestroyWindow(window)) {
            state = MainWindowsState::READY;
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        return ErrorCode::SUCCESS;
    }

    void MainWindows::Impl::on_window_destroyed() noexcept {
        window = nullptr;
        if (state == MainWindowsState::READY) {
            state = MainWindowsState::CLOSING;
        }
    }
}  // namespace view_ferry
