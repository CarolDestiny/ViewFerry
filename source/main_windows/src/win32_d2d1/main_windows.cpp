// SPDX-License-Identifier: Apache-2.0

#if defined(_WIN32)

#include <new>

#include "main_windows_impl.hpp"

namespace view_ferry {

    MainWindows::MainWindows() noexcept : impl_(nullptr) {}

    MainWindows::~MainWindows() noexcept {
        if (impl_ != nullptr) {
            destruct();
        }
    }

    ErrorCode MainWindows::construct() noexcept {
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
            CreateThread(nullptr, 0, main_windows_detail::window_thread_main,
                         &runtime, 0, nullptr);
        if (runtime.thread == nullptr) {
            delete implementation;
            return ErrorCode::THREAD_START_FAILED;
        }

        {
            std::unique_lock<std::mutex> lock(runtime.mutex);
            runtime.startup_condition.wait(
                lock, [&runtime] { return runtime.loop_ready; });
        }

        const auto result = main_windows_detail::request_create_window(runtime);
        if (result != ErrorCode::SUCCESS) {
            main_windows_detail::request_destroy_runtime(runtime);
            WaitForSingleObject(runtime.thread, INFINITE);
            CloseHandle(runtime.thread);
            delete implementation;
            return result;
        }

        impl_ = implementation;
        return ErrorCode::SUCCESS;
    }

    ErrorCode MainWindows::destruct() noexcept {
        if (impl_ == nullptr) {
            return ErrorCode::SUCCESS;
        }

        const auto result =
            main_windows_detail::request_destroy_runtime(impl_->runtime);
        if (result != ErrorCode::SUCCESS) {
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

    ErrorCode MainWindows::show() noexcept {
        return impl_ == nullptr
                   ? ErrorCode::NOT_CONSTRUCTED
                   : main_windows_detail::request_show_window(impl_->runtime);
    }

    ErrorCode MainWindows::close() noexcept {
        return impl_ == nullptr
                   ? ErrorCode::NOT_CONSTRUCTED
                   : main_windows_detail::request_close_window(impl_->runtime);
    }

    ErrorCode MainWindows::join() noexcept {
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
        if (thread == nullptr ||
            WaitForSingleObject(thread, INFINITE) != WAIT_OBJECT_0) {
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

    MainWindowsState MainWindows::state() const noexcept {
        if (impl_ == nullptr) {
            return MainWindowsState::EMPTY;
        }
        MainWindowsState result = MainWindowsState::FAILED;
        return main_windows_detail::query_state(impl_->runtime, result) ==
                       ErrorCode::SUCCESS
                   ? result
                   : MainWindowsState::FAILED;
    }

}  // namespace view_ferry

#else

#include <view_ferry/main_windows.hpp>

namespace view_ferry {

    struct MainWindows::Impl {};
    MainWindows::MainWindows() noexcept : impl_(nullptr) {}
    MainWindows::~MainWindows() noexcept = default;
    ErrorCode MainWindows::construct() noexcept {
        return ErrorCode::WINDOW_CREATION_FAILED;
    }
    ErrorCode MainWindows::destruct() noexcept { return ErrorCode::SUCCESS; }
    ErrorCode MainWindows::show() noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::close() noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::join() noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    MainWindowsState MainWindows::state() const noexcept {
        return MainWindowsState::EMPTY;
    }

}  // namespace view_ferry

#endif
