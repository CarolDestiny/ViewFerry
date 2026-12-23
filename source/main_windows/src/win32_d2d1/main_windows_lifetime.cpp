// SPDX-License-Identifier: Apache-2.0

#include <memory>
#include <new>

#include "main_windows_impl.hpp"

namespace view_ferry {
    namespace {
        constexpr wchar_t WINDOW_CLASS_NAME[] = L"ViewFerry.MainWindows";
    }

    MainWindows::MainWindows() noexcept : impl_(nullptr) {}

    MainWindows::~MainWindows() noexcept { destruct(); }

    ErrorCode MainWindows::construct() noexcept {
        if (impl_) {
            return ErrorCode::ALREADY_CONSTRUCTED;
        }
        std::unique_ptr<Impl> impl(new (std::nothrow) Impl);
        if (!impl) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto started = impl->start_thread();
        if (started != ErrorCode::SUCCESS) {
            return started;
        }

        Impl::Command create(Impl::CommandType::NEED_CREATE_WINDOW);
        const auto result = impl->post_and_wait(create);
        if (result != ErrorCode::SUCCESS) {
            // A failed creation leaves no HWND. Stop the queue before releasing
            // it.
            PostThreadMessageW(impl->thread_id, WM_QUIT, 0, 0);
            WaitForSingleObject(impl->thread, INFINITE);
            return result;
        }
        impl_ = impl.release();
        return ErrorCode::SUCCESS;
    }

    ErrorCode MainWindows::Impl::handle_create_window() noexcept {
        if (state != MainWindowsState::CONSTRUCTING) {
            return ErrorCode::INVALID_STATE;
        }
        const auto instance = GetModuleHandleW(nullptr);
        WNDCLASSEXW cls = {};
        cls.cbSize = sizeof(cls);
        cls.hInstance = instance;
        cls.lpfnWndProc = window_proc;
        cls.lpszClassName = WINDOW_CLASS_NAME;
        cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        // Paint the uncovered client area with the same white base as controls.
        cls.hbrBackground = static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH));
        if (!RegisterClassExW(&cls)) {
            if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS ||
                !GetClassInfoExW(instance, WINDOW_CLASS_NAME, &cls) ||
                cls.lpfnWndProc != window_proc) {
                return ErrorCode::WINDOW_CLASS_REGISTRATION_FAILED;
            }
        }
        window =
            CreateWindowExW(0, WINDOW_CLASS_NAME, L"ViewFerry",
                            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                            CW_USEDEFAULT, CW_USEDEFAULT,
                            640, 480, nullptr, nullptr, instance, this);
        if (!window) {
            return ErrorCode::WINDOW_CREATION_FAILED;
        }
        dispatch_window.store(window, std::memory_order_release);
        state = MainWindowsState::READY;
        return ErrorCode::SUCCESS;
    }

    ErrorCode MainWindows::destruct() noexcept {
        if (!impl_) {
            return ErrorCode::SUCCESS;
        }
        if (GetCurrentThreadId() == impl_->thread_id) {
            return ErrorCode::SELF_JOIN;
        }
        Impl::Command destroy(Impl::CommandType::NEED_DESTROY_RUNTIME);
        const auto result = impl_->post_and_wait(destroy);
        if (result != ErrorCode::SUCCESS) {
            if (destroy.complete) {
                std::lock_guard<std::mutex> lock(impl_->mutex);
                impl_->stopping = false;
            }
            return result;
        }
        const auto joined = join();
        if (joined == ErrorCode::SUCCESS) {
            delete impl_;
            impl_ = nullptr;
        }
        return joined;
    }

    ErrorCode MainWindows::Impl::handle_destroy_runtime() noexcept {
        if (active || state == MainWindowsState::DESTRUCTING) {
            return ErrorCode::INVALID_STATE;
        }
        const auto previous = state;
        state = MainWindowsState::DESTRUCTING;
        if (window && !DestroyWindow(window)) {
            state = previous;
            return ErrorCode::DESTRUCTION_FAILED;
        }
        PostQuitMessage(0);
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
