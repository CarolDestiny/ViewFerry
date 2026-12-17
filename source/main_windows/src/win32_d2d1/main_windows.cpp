// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/main_windows.hpp>

#if defined(_WIN32)

#include <windows.h>

#include <condition_variable>
#include <mutex>
#include <new>

namespace {

    constexpr wchar_t kWindowClassName[] = L"ViewFerry.MainWindows";

    struct Runtime {
        std::condition_variable startup_condition;
        std::mutex mutex;
        HANDLE thread = nullptr;
        DWORD thread_id = 0;
        HWND window = nullptr;
        view_ferry::MainWindowsState state =
            view_ferry::MainWindowsState::EMPTY;
        bool startup_complete = false;
        view_ferry::ErrorCode startup_result =
            view_ferry::ErrorCode::WINDOW_CREATION_FAILED;
    };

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
                        view_ferry::MainWindowsState::STOPPED) {
                        runtime->state = view_ferry::MainWindowsState::CLOSING;
                    }
                }
                PostQuitMessage(0);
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

    void signal_startup(Runtime& runtime,
                        view_ferry::ErrorCode result) noexcept {
        {
            std::lock_guard<std::mutex> lock(runtime.mutex);
            runtime.startup_result = result;
            runtime.startup_complete = true;
        }
        runtime.startup_condition.notify_one();
    }

    DWORD WINAPI window_thread_main(void* parameter) noexcept {
        auto& runtime = *static_cast<Runtime*>(parameter);
        const auto class_result = register_window_class();
        if (class_result != view_ferry::ErrorCode::SUCCESS) {
            signal_startup(runtime, class_result);
            return 0;
        }

        const auto instance = GetModuleHandleW(nullptr);
        const auto window =
            CreateWindowExW(0, kWindowClassName, L"ViewFerry",
                            WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                            640, 480, nullptr, nullptr, instance, &runtime);
        if (window == nullptr) {
            signal_startup(runtime,
                           view_ferry::ErrorCode::WINDOW_CREATION_FAILED);
            return 0;
        }

        {
            std::lock_guard<std::mutex> lock(runtime.mutex);
            runtime.thread_id = GetCurrentThreadId();
            runtime.window = window;
        }
        signal_startup(runtime, view_ferry::ErrorCode::SUCCESS);

        MSG message = {};
        while (GetMessageW(&message, nullptr, 0, 0) > 0) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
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
    {
        std::lock_guard<std::mutex> lock(runtime.mutex);
        runtime.state = MainWindowsState::CONSTRUCTING;
    }
    runtime.thread =
        CreateThread(nullptr, 0, window_thread_main, &runtime, 0, nullptr);
    if (runtime.thread == nullptr) {
        delete implementation;
        return ErrorCode::THREAD_START_FAILED;
    }

    {
        std::unique_lock<std::mutex> lock(runtime.mutex);
        runtime.startup_condition.wait(
            lock, [&runtime] { return runtime.startup_complete; });
        if (runtime.startup_result != ErrorCode::SUCCESS) {
            const auto result = runtime.startup_result;
            lock.unlock();
            WaitForSingleObject(runtime.thread, INFINITE);
            CloseHandle(runtime.thread);
            delete implementation;
            return result;
        }
        runtime.state = MainWindowsState::READY;
    }

    impl_ = implementation;
    return ErrorCode::SUCCESS;
}

view_ferry::ErrorCode view_ferry::MainWindows::destruct() noexcept {
    if (impl_ == nullptr) {
        return ErrorCode::SUCCESS;
    }
    const auto close_result = close();
    if (close_result != ErrorCode::SUCCESS &&
        close_result != ErrorCode::WINDOW_CLOSING) {
        return close_result;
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
    std::lock_guard<std::mutex> lock(impl_->runtime.mutex);
    if (impl_->runtime.state != MainWindowsState::READY ||
        impl_->runtime.window == nullptr) {
        return impl_->runtime.state == MainWindowsState::CLOSING
                   ? ErrorCode::WINDOW_CLOSING
                   : ErrorCode::INVALID_STATE;
    }
    ShowWindow(impl_->runtime.window, SW_SHOW);
    UpdateWindow(impl_->runtime.window);
    return ErrorCode::SUCCESS;
}

view_ferry::ErrorCode view_ferry::MainWindows::close() noexcept {
    if (impl_ == nullptr) {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    std::lock_guard<std::mutex> lock(impl_->runtime.mutex);
    if (impl_->runtime.state == MainWindowsState::CLOSING ||
        impl_->runtime.state == MainWindowsState::STOPPED) {
        return ErrorCode::WINDOW_CLOSING;
    }
    if (impl_->runtime.state != MainWindowsState::READY ||
        impl_->runtime.window == nullptr) {
        return ErrorCode::INVALID_STATE;
    }
    if (!PostMessageW(impl_->runtime.window, WM_CLOSE, 0, 0)) {
        return ErrorCode::WINDOW_OPERATION_FAILED;
    }
    impl_->runtime.state = MainWindowsState::CLOSING;
    return ErrorCode::SUCCESS;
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
        impl_->runtime.state = MainWindowsState::STOPPED;
    }
    return ErrorCode::SUCCESS;
}

view_ferry::MainWindowsState view_ferry::MainWindows::state() const noexcept {
    if (impl_ == nullptr) {
        return MainWindowsState::EMPTY;
    }
    std::lock_guard<std::mutex> lock(impl_->runtime.mutex);
    return impl_->runtime.state;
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
