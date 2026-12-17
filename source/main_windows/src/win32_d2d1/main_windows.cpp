// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/main_windows.hpp>

#if defined(_WIN32)

#include <windows.h>

#include <condition_variable>
#include <mutex>
#include <new>

namespace {

    constexpr wchar_t kWindowClassName[] = L"ViewFerry.MainWindows";
    constexpr UINT kDispatchMessage = WM_APP + 1;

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
        view_ferry::ErrorCode result = view_ferry::ErrorCode::INVALID_STATE;
        view_ferry::MainWindowsState state_result =
            view_ferry::MainWindowsState::FAILED;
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
        view_ferry::MainWindowsState state =
            view_ferry::MainWindowsState::EMPTY;
        bool loop_ready = false;
    };

    void complete_command(Command& command,
                          view_ferry::ErrorCode result) noexcept {
        {
            std::lock_guard<std::mutex> lock(command.mutex);
            command.result = result;
            command.complete = true;
        }
        command.condition.notify_one();
    }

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

        switch (message) {
            case WM_CLOSE:
                DestroyWindow(window);
                return 0;
            case WM_DESTROY:
                if (runtime != nullptr) {
                    std::lock_guard<std::mutex> lock(runtime->mutex);
                    runtime->window = nullptr;
                    if (runtime->state !=
                            view_ferry::MainWindowsState::DESTRUCTING &&
                        runtime->state !=
                            view_ferry::MainWindowsState::STOPPED) {
                        runtime->state = view_ferry::MainWindowsState::CLOSING;
                    }
                }
                return 0;
            default:
                return DefWindowProcW(window, message, w_param, l_param);
        }
    }

    view_ferry::ErrorCode register_window_class() noexcept {
        static std::once_flag once;
        static view_ferry::ErrorCode result =
            view_ferry::ErrorCode::WINDOW_CLASS_REGISTRATION_FAILED;
        std::call_once(once, [] {
            WNDCLASSEXW window_class = {};
            window_class.cbSize = sizeof(window_class);
            window_class.hInstance = GetModuleHandleW(nullptr);
            window_class.lpfnWndProc = window_proc;
            window_class.lpszClassName = kWindowClassName;
            window_class.hCursor =
                LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
            if (RegisterClassExW(&window_class) != 0 ||
                GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
                result = view_ferry::ErrorCode::SUCCESS;
            }
        });
        return result;
    }

    void handle_command(Runtime& runtime, Command& command) noexcept {
        switch (command.type) {
            case CommandType::NEED_CREATE_WINDOW: {
                if (runtime.state !=
                    view_ferry::MainWindowsState::CONSTRUCTING) {
                    complete_command(command,
                                     view_ferry::ErrorCode::INVALID_STATE);
                    return;
                }

                const auto class_result = register_window_class();
                if (class_result != view_ferry::ErrorCode::SUCCESS) {
                    complete_command(command, class_result);
                    return;
                }

                const auto instance = GetModuleHandleW(nullptr);
                runtime.window = CreateWindowExW(
                    0, kWindowClassName, L"ViewFerry", WS_OVERLAPPEDWINDOW,
                    CW_USEDEFAULT, CW_USEDEFAULT, 640, 480, nullptr, nullptr,
                    instance, &runtime);
                if (runtime.window == nullptr) {
                    complete_command(
                        command, view_ferry::ErrorCode::WINDOW_CREATION_FAILED);
                    return;
                }
                runtime.state = view_ferry::MainWindowsState::READY;
                complete_command(command, view_ferry::ErrorCode::SUCCESS);
                return;
            }
            case CommandType::NEED_SHOW_WINDOW:
                if (runtime.state != view_ferry::MainWindowsState::READY ||
                    runtime.window == nullptr) {
                    complete_command(
                        command,
                        runtime.state == view_ferry::MainWindowsState::CLOSING
                            ? view_ferry::ErrorCode::WINDOW_CLOSING
                            : view_ferry::ErrorCode::INVALID_STATE);
                    return;
                }
                ShowWindow(runtime.window, SW_SHOW);
                UpdateWindow(runtime.window);
                complete_command(command, view_ferry::ErrorCode::SUCCESS);
                return;
            case CommandType::NEED_CLOSE_WINDOW:
                if (runtime.state == view_ferry::MainWindowsState::CLOSING ||
                    runtime.state == view_ferry::MainWindowsState::STOPPED) {
                    complete_command(command,
                                     view_ferry::ErrorCode::WINDOW_CLOSING);
                    return;
                }
                if (runtime.state != view_ferry::MainWindowsState::READY ||
                    runtime.window == nullptr) {
                    complete_command(command,
                                     view_ferry::ErrorCode::INVALID_STATE);
                    return;
                }
                runtime.state = view_ferry::MainWindowsState::CLOSING;
                DestroyWindow(runtime.window);
                complete_command(command, view_ferry::ErrorCode::SUCCESS);
                return;
            case CommandType::NEED_DESTROY_RUNTIME:
                if (runtime.state != view_ferry::MainWindowsState::STOPPED) {
                    runtime.state = view_ferry::MainWindowsState::DESTRUCTING;
                }
                if (runtime.window != nullptr) {
                    DestroyWindow(runtime.window);
                }
                PostQuitMessage(0);
                complete_command(command, view_ferry::ErrorCode::SUCCESS);
                return;
            case CommandType::QUERY_STATE:
                command.state_result = runtime.state;
                complete_command(command, view_ferry::ErrorCode::SUCCESS);
                return;
        }
    }

    void dispatch_message(Runtime& runtime, MSG& message) noexcept {
        if (message.message == kDispatchMessage) {
            auto* command = reinterpret_cast<Command*>(message.lParam);
            if (command != nullptr) {
                handle_command(runtime, *command);
            }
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
            command.condition.wait(lock,
                                   [&command] { return command.complete; });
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
            const auto result = GetMessageW(&message, nullptr, 0, 0);
            if (result <= 0) {
                return false;
            }
            dispatch_message(runtime, message);
        }
    }

    view_ferry::ErrorCode submit_command(
        Runtime& runtime, CommandType type,
        view_ferry::MainWindowsState* state_result = nullptr) noexcept {
        auto* command = new (std::nothrow) Command(type);
        if (command == nullptr) {
            return view_ferry::ErrorCode::OUT_OF_MEMORY;
        }

        DWORD thread_id = 0;
        {
            std::lock_guard<std::mutex> lock(runtime.mutex);
            thread_id = runtime.thread_id;
        }
        if (thread_id == 0 ||
            !PostThreadMessageW(thread_id, kDispatchMessage, 0,
                                reinterpret_cast<LPARAM>(command))) {
            delete command;
            return view_ferry::ErrorCode::WINDOW_OPERATION_FAILED;
        }

        if (!wait_for_command(runtime, *command)) {
            delete command;
            return view_ferry::ErrorCode::THREAD_JOIN_FAILED;
        }

        view_ferry::ErrorCode result = view_ferry::ErrorCode::INVALID_STATE;
        {
            std::lock_guard<std::mutex> lock(command->mutex);
            result = command->result;
        }
        if (state_result != nullptr) {
            *state_result = command->state_result;
        }
        delete command;
        return result;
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
            runtime.state = view_ferry::MainWindowsState::STOPPED;
        }
        return 0;
    }

}  // namespace

struct view_ferry::MainWindows::Impl {
    Runtime runtime;
};

view_ferry::MainWindows::MainWindows() noexcept : impl_(nullptr) {}

view_ferry::MainWindows::~MainWindows() noexcept {
    if (impl_ != nullptr) {
        destruct();
    }
}

view_ferry::ErrorCode view_ferry::MainWindows::construct() noexcept {
    if (impl_ != nullptr) {
        return ErrorCode::ALREADY_CONSTRUCTED;
    }

    auto* implementation = new (std::nothrow) Impl;
    if (implementation == nullptr) {
        return ErrorCode::OUT_OF_MEMORY;
    }

    auto& runtime = implementation->runtime;
    runtime.state = MainWindowsState::CONSTRUCTING;
    runtime.thread =
        CreateThread(nullptr, 0, window_thread_main, &runtime, 0, nullptr);
    if (runtime.thread == nullptr) {
        delete implementation;
        return ErrorCode::THREAD_START_FAILED;
    }

    {
        std::unique_lock<std::mutex> lock(runtime.mutex);
        runtime.startup_condition.wait(
            lock, [&runtime] { return runtime.loop_ready; });
    }

    const auto result =
        submit_command(runtime, CommandType::NEED_CREATE_WINDOW);
    if (result != ErrorCode::SUCCESS) {
        submit_command(runtime, CommandType::NEED_DESTROY_RUNTIME);
        WaitForSingleObject(runtime.thread, INFINITE);
        CloseHandle(runtime.thread);
        delete implementation;
        return result;
    }

    impl_ = implementation;
    return ErrorCode::SUCCESS;
}

view_ferry::ErrorCode view_ferry::MainWindows::destruct() noexcept {
    if (impl_ == nullptr) {
        return ErrorCode::SUCCESS;
    }

    const auto result =
        submit_command(impl_->runtime, CommandType::NEED_DESTROY_RUNTIME);
    if (result != ErrorCode::SUCCESS && result != ErrorCode::WINDOW_CLOSING) {
        return result;
    }
    const auto join_result = join();
    if (join_result != ErrorCode::SUCCESS) {
        return join_result;
    }
    delete impl_;
    impl_ = nullptr;
    return ErrorCode::SUCCESS;
}

view_ferry::ErrorCode view_ferry::MainWindows::show() noexcept {
    if (impl_ == nullptr) {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    return submit_command(impl_->runtime, CommandType::NEED_SHOW_WINDOW);
}

view_ferry::ErrorCode view_ferry::MainWindows::close() noexcept {
    if (impl_ == nullptr) {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    return submit_command(impl_->runtime, CommandType::NEED_CLOSE_WINDOW);
}

view_ferry::ErrorCode view_ferry::MainWindows::join() noexcept {
    if (impl_ == nullptr) {
        return ErrorCode::NOT_CONSTRUCTED;
    }

    HANDLE thread = nullptr;
    DWORD thread_id = 0;
    {
        std::lock_guard<std::mutex> lock(impl_->runtime.mutex);
        thread = impl_->runtime.thread;
        thread_id = impl_->runtime.thread_id;
    }
    if (thread_id != 0 && GetCurrentThreadId() == thread_id) {
        return ErrorCode::SELF_JOIN;
    }
    if (thread == nullptr) {
        return state() == MainWindowsState::STOPPED
                   ? ErrorCode::SUCCESS
                   : ErrorCode::THREAD_JOIN_FAILED;
    }
    if (WaitForSingleObject(thread, INFINITE) != WAIT_OBJECT_0) {
        return ErrorCode::THREAD_JOIN_FAILED;
    }
    if (!CloseHandle(thread)) {
        return ErrorCode::THREAD_JOIN_FAILED;
    }
    {
        std::lock_guard<std::mutex> lock(impl_->runtime.mutex);
        impl_->runtime.thread = nullptr;
    }
    return ErrorCode::SUCCESS;
}

view_ferry::MainWindowsState view_ferry::MainWindows::state() const noexcept {
    if (impl_ == nullptr) {
        return MainWindowsState::EMPTY;
    }

    MainWindowsState result = MainWindowsState::FAILED;
    if (submit_command(impl_->runtime, CommandType::QUERY_STATE, &result) ==
        ErrorCode::SUCCESS) {
        return result;
    }

    return MainWindowsState::FAILED;
}

#else

struct view_ferry::MainWindows::Impl {};

view_ferry::MainWindows::MainWindows() noexcept : impl_(nullptr) {}
view_ferry::MainWindows::~MainWindows() noexcept = default;
view_ferry::ErrorCode view_ferry::MainWindows::construct() noexcept {
    return ErrorCode::WINDOW_CREATION_FAILED;
}
view_ferry::ErrorCode view_ferry::MainWindows::destruct() noexcept {
    return ErrorCode::SUCCESS;
}
view_ferry::ErrorCode view_ferry::MainWindows::show() noexcept {
    return ErrorCode::NOT_CONSTRUCTED;
}
view_ferry::ErrorCode view_ferry::MainWindows::close() noexcept {
    return ErrorCode::NOT_CONSTRUCTED;
}
view_ferry::ErrorCode view_ferry::MainWindows::join() noexcept {
    return ErrorCode::NOT_CONSTRUCTED;
}
view_ferry::MainWindowsState view_ferry::MainWindows::state() const noexcept {
    return MainWindowsState::EMPTY;
}

#endif
