// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    MainWindowsState MainWindows::state() const noexcept {
        if (!impl_) {
            return MainWindowsState::EMPTY;
        }
        Impl::Command command(Impl::CommandType::QUERY_STATE);
        return impl_->post_and_wait(command) == ErrorCode::SUCCESS
                   ? command.state_result
                   : MainWindowsState::FAILED;
    }

    ErrorCode MainWindows::Impl::handle_query_state(
        MainWindowsState& result) const noexcept {
        result = state;
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
