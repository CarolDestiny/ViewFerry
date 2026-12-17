// SPDX-License-Identifier: Apache-2.0

#include <new>

#include "main_windows_impl.hpp"
#include "win32_message_ids.hpp"

namespace view_ferry {
    namespace main_windows_detail {

        void complete_command(Command& command, ErrorCode result) noexcept {
            {
                std::lock_guard<std::mutex> lock(command.mutex);
                command.result = result;
                command.complete = true;
            }
            command.condition.notify_one();
        }

        namespace {

            void dispatch_message(Runtime& runtime, MSG& message) noexcept {
                if (message.message == kDispatchCommandMessage) {
                    auto* command = reinterpret_cast<Command*>(message.lParam);
                    if (command == nullptr) {
                        return;
                    }

                    ErrorCode result = ErrorCode::INVALID_STATE;
                    switch (command->type) {
                        case CommandType::NEED_CREATE_WINDOW:
                            result = handle_create_window(runtime);
                            break;
                        case CommandType::NEED_SHOW_WINDOW:
                            result = handle_show_window(runtime);
                            break;
                        case CommandType::NEED_CLOSE_WINDOW:
                            result = handle_close_window(runtime);
                            break;
                        case CommandType::NEED_DESTROY_RUNTIME:
                            result = handle_destroy_runtime(runtime);
                            break;
                        case CommandType::QUERY_STATE:
                            result = handle_query_state(runtime, *command);
                            break;
                    }
                    complete_command(*command, result);
                    return;
                }

                TranslateMessage(&message);
                DispatchMessageW(&message);
            }

            bool wait_for_command(Runtime& runtime, Command& command) noexcept {
                DWORD thread_id = 0;
                {
                    std::lock_guard<std::mutex> lock(runtime.mutex);
                    thread_id = runtime.thread_id;
                }
                if (GetCurrentThreadId() != thread_id) {
                    std::unique_lock<std::mutex> lock(command.mutex);
                    command.condition.wait(
                        lock, [&command] { return command.complete; });
                    return true;
                }

                for (;;) {
                    {
                        std::lock_guard<std::mutex> lock(command.mutex);
                        if (command.complete) {
                            return true;
                        }
                    }
                    MSG message = {};
                    if (GetMessageW(&message, nullptr, 0, 0) <= 0) {
                        return false;
                    }
                    dispatch_message(runtime, message);
                }
            }

        }  // namespace

        bool post_and_wait(Runtime& runtime, Command& command) noexcept {
            DWORD thread_id = 0;
            {
                std::lock_guard<std::mutex> lock(runtime.mutex);
                thread_id = runtime.thread_id;
            }
            if (thread_id == 0 ||
                !PostThreadMessageW(thread_id, kDispatchCommandMessage, 0,
                                    reinterpret_cast<LPARAM>(&command))) {
                return false;
            }
            return wait_for_command(runtime, command);
        }

        DWORD WINAPI window_thread_main(void* parameter) noexcept {
            auto& runtime = *static_cast<Runtime*>(parameter);
            MSG message = {};
            PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE);
            {
                std::lock_guard<std::mutex> lock(runtime.mutex);
                runtime.thread_id = GetCurrentThreadId();
                runtime.loop_ready = true;
            }
            runtime.startup_condition.notify_one();

            while (GetMessageW(&message, nullptr, 0, 0) > 0) {
                dispatch_message(runtime, message);
            }

            {
                std::lock_guard<std::mutex> lock(runtime.mutex);
                runtime.window = nullptr;
                runtime.state = MainWindowsState::STOPPED;
            }
            return 0;
        }

    }  // namespace main_windows_detail
}  // namespace view_ferry
