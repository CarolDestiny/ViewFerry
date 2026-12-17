// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    ErrorCode MainWindows::show() noexcept {
        return impl_ ? impl_->set_visibility(true) : ErrorCode::NOT_CONSTRUCTED;
    }

    ErrorCode MainWindows::hide() noexcept {
        return impl_ ? impl_->set_visibility(false)
                     : ErrorCode::NOT_CONSTRUCTED;
    }

    ErrorCode MainWindows::Impl::set_visibility(bool visible) noexcept {
        Command command(CommandType::SET_VISIBILITY);
        command.visible = visible;
        return post_and_wait(command);
    }

    ErrorCode MainWindows::is_visible(bool& visible) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::QUERY_VISIBILITY);
        const auto result = impl_->post_and_wait(command);
        if (result == ErrorCode::SUCCESS) {
            visible = command.visible;
        }
        return result;
    }

    ErrorCode MainWindows::Impl::handle_set_visibility(bool visible) noexcept {
        if (state != MainWindowsState::READY || !window) {
            return state == MainWindowsState::CLOSING
                       ? ErrorCode::WINDOW_CLOSING
                       : ErrorCode::INVALID_STATE;
        }
        // ShowWindow returns the previous visibility, not a success flag.
        ShowWindow(window, visible ? SW_SHOW : SW_HIDE);
        if (visible && window) {
            UpdateWindow(window);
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
