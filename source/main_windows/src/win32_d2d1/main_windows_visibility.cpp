// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    ErrorCode MainWindows::Impl::handle_set_visibility(bool visible,
                                                       bool activate) noexcept {
        if (state != MainWindowsState::READY || !window) {
            return state == MainWindowsState::CLOSING
                       ? ErrorCode::WINDOW_CLOSING
                       : ErrorCode::INVALID_STATE;
        }
        if (visible && !activate) {
            // Preserve the stacking order and avoid first-show activation
            // overrides from a launcher's STARTUPINFO.
            constexpr UINT flags = SWP_SHOWWINDOW | SWP_NOACTIVATE |
                                   SWP_NOZORDER | SWP_NOSIZE | SWP_NOMOVE;
            if (!SetWindowPos(window, nullptr, 0, 0, 0, 0, flags)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
        } else {
            // ShowWindow returns the previous visibility, not a success flag.
            ShowWindow(window, visible ? SW_SHOW : SW_HIDE);
            if (window && !IsWindowVisible(window)) {
                control_detail::Backend::release_subtree_focus(window);
            }
        }
        if (visible && window) {
            // Refresh the uncovered background now. A recursive UpdateWindow
            // would run every child's first draw inside the visibility request.
            RedrawWindow(window, nullptr, nullptr,
                         RDW_UPDATENOW | RDW_NOCHILDREN);
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode MainWindows::Impl::handle_query_visibility(
        bool& visible) const noexcept {
        if (state != MainWindowsState::READY || !window) {
            return state == MainWindowsState::CLOSING
                       ? ErrorCode::WINDOW_CLOSING
                       : ErrorCode::INVALID_STATE;
        }
        visible = IsWindowVisible(window) != FALSE;
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
