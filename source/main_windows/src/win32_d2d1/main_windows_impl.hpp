// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_MAIN_WINDOWS_IMPL_HPP_
#define VIEW_FERRY_MAIN_WINDOWS_IMPL_HPP_

#include <windows.h>

#include <condition_variable>
#include <mutex>
#include <view_ferry/main_windows.hpp>

namespace view_ferry {
    namespace main_windows_detail {

        enum class CommandType {
            NEED_CREATE_WINDOW,
            NEED_SHOW_WINDOW,
            NEED_CLOSE_WINDOW,
            NEED_DESTROY_RUNTIME,
            QUERY_STATE,
        };

        struct Command {
            explicit Command(CommandType command_type) noexcept
                : type(command_type) {}

            CommandType type;
            ErrorCode result = ErrorCode::INVALID_STATE;
            MainWindowsState state_result = MainWindowsState::FAILED;
            std::condition_variable condition;
            std::mutex mutex;
            bool complete = false;
        };

        struct Runtime {
            std::condition_variable startup_condition;
            std::mutex mutex;
            HANDLE thread = nullptr;
            DWORD thread_id = 0;
            HWND window = nullptr;
            MainWindowsState state = MainWindowsState::EMPTY;
            bool loop_ready = false;
        };

        void complete_command(Command& command, ErrorCode result) noexcept;
        bool post_and_wait(Runtime& runtime, Command& command) noexcept;
        ErrorCode register_window_class() noexcept;
        LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM w_param,
                                     LPARAM l_param);
        DWORD WINAPI window_thread_main(void* parameter) noexcept;

        ErrorCode handle_create_window(Runtime& runtime) noexcept;
        ErrorCode handle_show_window(Runtime& runtime) noexcept;
        ErrorCode handle_close_window(Runtime& runtime) noexcept;
        ErrorCode handle_destroy_runtime(Runtime& runtime) noexcept;
        ErrorCode handle_query_state(Runtime& runtime,
                                     Command& command) noexcept;
        ErrorCode request_create_window(Runtime& runtime) noexcept;
        ErrorCode request_show_window(Runtime& runtime) noexcept;
        ErrorCode request_close_window(Runtime& runtime) noexcept;
        ErrorCode request_destroy_runtime(Runtime& runtime) noexcept;
        ErrorCode query_state(Runtime& runtime,
                              MainWindowsState& result) noexcept;

    }  // namespace main_windows_detail

    struct MainWindows::Impl {
        main_windows_detail::Runtime runtime;
    };

}  // namespace view_ferry

#endif  // VIEW_FERRY_MAIN_WINDOWS_IMPL_HPP_
