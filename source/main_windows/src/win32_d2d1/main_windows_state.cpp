// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"
#include "win32_message_ids.hpp"

namespace view_ferry {
    namespace main_windows_detail {

        ErrorCode handle_query_state(Runtime& runtime,
                                     Command& command) noexcept {
            command.state_result = runtime.state;
            return ErrorCode::SUCCESS;
        }

        ErrorCode query_state(Runtime& runtime,
                              MainWindowsState& result) noexcept {
            Command command(CommandType::QUERY_STATE);
            if (!post_and_wait(runtime, command)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            result = command.state_result;
            return command.result;
        }

    }  // namespace main_windows_detail
}  // namespace view_ferry
