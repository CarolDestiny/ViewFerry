// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    ErrorCode MainWindows::Impl::handle_close_window() noexcept {
        if (state == MainWindowsState::CLOSING ||
            state == MainWindowsState::STOPPED) {
            return ErrorCode::WINDOW_CLOSING;
        }
        if (state != MainWindowsState::READY || !window) {
            return ErrorCode::INVALID_STATE;
        }
        if (active) {
            EndMenu();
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
        for (const auto& binding : observation_bindings) {
            ObservationChange change;
            observation.detach(binding.identity, change);
        }
        observation_bindings.clear();
        if (state == MainWindowsState::READY) {
            state = MainWindowsState::CLOSING;
        }
    }
}  // namespace view_ferry
