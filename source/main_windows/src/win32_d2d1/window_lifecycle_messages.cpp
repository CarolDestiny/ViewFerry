// SPDX-License-Identifier: Apache-2.0

#include <mutex>

#include "main_windows_impl.hpp"
#include "win32_message_ids.hpp"

namespace view_ferry {
    namespace main_windows_detail {
        namespace {

            ErrorCode send_lifecycle_command(Runtime& runtime,
                                             CommandType type) noexcept {
                Command command(type);
                if (!post_and_wait(runtime, command)) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                std::lock_guard<std::mutex> lock(command.mutex);
                return command.result;
            }

        }  // namespace

        LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM w_param,
                                     LPARAM l_param) {
            auto* runtime = reinterpret_cast<Runtime*>(
                GetWindowLongPtrW(window, GWLP_USERDATA));
            if (message == WM_NCCREATE) {
                const auto* create_struct =
                    reinterpret_cast<const CREATESTRUCTW*>(l_param);
                runtime = static_cast<Runtime*>(create_struct->lpCreateParams);
                SetWindowLongPtrW(window, GWLP_USERDATA,
                                  reinterpret_cast<LONG_PTR>(runtime));
            }

            if (message == WM_CLOSE) {
                DestroyWindow(window);
                return 0;
            }
            if (message == WM_DESTROY) {
                if (runtime != nullptr) {
                    std::lock_guard<std::mutex> lock(runtime->mutex);
                    runtime->window = nullptr;
                    if (runtime->state == MainWindowsState::READY) {
                        runtime->state = MainWindowsState::CLOSING;
                    }
                }
                return 0;
            }
            return DefWindowProcW(window, message, w_param, l_param);
        }

        ErrorCode register_window_class() noexcept {
            static std::once_flag once;
            static ErrorCode result =
                ErrorCode::WINDOW_CLASS_REGISTRATION_FAILED;
            std::call_once(once, [] {
                WNDCLASSEXW window_class = {};
                window_class.cbSize = sizeof(window_class);
                window_class.hInstance = GetModuleHandleW(nullptr);
                window_class.lpfnWndProc = window_proc;
                window_class.lpszClassName = L"ViewFerry.MainWindows";
                window_class.hCursor =
                    LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
                if (RegisterClassExW(&window_class) != 0 ||
                    GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
                    result = ErrorCode::SUCCESS;
                }
            });
            return result;
        }

        ErrorCode handle_create_window(Runtime& runtime) noexcept {
            if (runtime.state != MainWindowsState::CONSTRUCTING) {
                return ErrorCode::INVALID_STATE;
            }
            const auto class_result = register_window_class();
            if (class_result != ErrorCode::SUCCESS) {
                return class_result;
            }

            runtime.window = CreateWindowExW(
                0, L"ViewFerry.MainWindows", L"ViewFerry", WS_OVERLAPPEDWINDOW,
                CW_USEDEFAULT, CW_USEDEFAULT, 640, 480, nullptr, nullptr,
                GetModuleHandleW(nullptr), &runtime);
            if (runtime.window == nullptr) {
                return ErrorCode::WINDOW_CREATION_FAILED;
            }
            runtime.state = MainWindowsState::READY;
            return ErrorCode::SUCCESS;
        }

        ErrorCode handle_show_window(Runtime& runtime) noexcept {
            if (runtime.state != MainWindowsState::READY ||
                runtime.window == nullptr) {
                return runtime.state == MainWindowsState::CLOSING
                           ? ErrorCode::WINDOW_CLOSING
                           : ErrorCode::INVALID_STATE;
            }
            ShowWindow(runtime.window, SW_SHOW);
            UpdateWindow(runtime.window);
            return ErrorCode::SUCCESS;
        }

        ErrorCode handle_close_window(Runtime& runtime) noexcept {
            if (runtime.state == MainWindowsState::CLOSING ||
                runtime.state == MainWindowsState::STOPPED) {
                return ErrorCode::WINDOW_CLOSING;
            }
            if (runtime.state != MainWindowsState::READY ||
                runtime.window == nullptr) {
                return ErrorCode::INVALID_STATE;
            }
            runtime.state = MainWindowsState::CLOSING;
            return DestroyWindow(runtime.window)
                       ? ErrorCode::SUCCESS
                       : ErrorCode::WINDOW_OPERATION_FAILED;
        }

        ErrorCode handle_destroy_runtime(Runtime& runtime) noexcept {
            if (runtime.state != MainWindowsState::STOPPED) {
                runtime.state = MainWindowsState::DESTRUCTING;
            }
            if (runtime.window != nullptr && !DestroyWindow(runtime.window)) {
                return ErrorCode::DESTRUCTION_FAILED;
            }
            PostQuitMessage(0);
            return ErrorCode::SUCCESS;
        }

        ErrorCode request_create_window(Runtime& runtime) noexcept {
            return send_lifecycle_command(runtime,
                                          CommandType::NEED_CREATE_WINDOW);
        }

        ErrorCode request_show_window(Runtime& runtime) noexcept {
            return send_lifecycle_command(runtime,
                                          CommandType::NEED_SHOW_WINDOW);
        }

        ErrorCode request_close_window(Runtime& runtime) noexcept {
            return send_lifecycle_command(runtime,
                                          CommandType::NEED_CLOSE_WINDOW);
        }

        ErrorCode request_destroy_runtime(Runtime& runtime) noexcept {
            return send_lifecycle_command(runtime,
                                          CommandType::NEED_DESTROY_RUNTIME);
        }

    }  // namespace main_windows_detail
}  // namespace view_ferry
