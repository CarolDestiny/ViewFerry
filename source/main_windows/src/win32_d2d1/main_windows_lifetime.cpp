// SPDX-License-Identifier: Apache-2.0

#include <memory>
#include <new>

#include "main_windows_impl.hpp"

namespace view_ferry {
    namespace {
        constexpr wchar_t WINDOW_CLASS_NAME[] = L"ViewFerry.MainWindows";
        constexpr wchar_t DISPATCH_CLASS_NAME[] = L"ViewFerry.Dispatch";

        bool register_class(HINSTANCE instance, const wchar_t* name,
                            WNDPROC procedure) noexcept {
            WNDCLASSEXW cls = {};
            cls.cbSize = sizeof(cls);
            cls.hInstance = instance;
            cls.lpfnWndProc = procedure;
            cls.lpszClassName = name;
            cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
            return RegisterClassExW(&cls) ||
                   (GetLastError() == ERROR_CLASS_ALREADY_EXISTS &&
                    GetClassInfoExW(instance, name, &cls) &&
                    cls.lpfnWndProc == procedure);
        }
    }  // namespace

    ErrorCode MainWindows::construct() noexcept {
        return Impl::construct(*this, nullptr);
    }

    ErrorCode MainWindows::Impl::construct(MainWindows& owner,
                                           ID2D1Factory* factory) noexcept {
        if (owner.impl_) {
            return ErrorCode::ALREADY_CONSTRUCTED;
        }
        std::unique_ptr<Impl> impl(new (std::nothrow) Impl);
        if (!impl) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        impl->d2d_factory = factory;
        const auto started = impl->start_thread();
        if (started != ErrorCode::SUCCESS) {
            return started;
        }

        owner.impl_ = impl.release();
        return ErrorCode::SUCCESS;
    }

    ErrorCode MainWindows::Impl::handle_create_window() noexcept {
        if (state != MainWindowsState::CONSTRUCTING) {
            return ErrorCode::INVALID_STATE;
        }
        const auto instance = GetModuleHandleW(nullptr);
        if (!register_class(instance, WINDOW_CLASS_NAME, window_proc) ||
            !register_class(instance, DISPATCH_CLASS_NAME, dispatch_proc)) {
            return ErrorCode::WINDOW_CLASS_REGISTRATION_FAILED;
        }
        dispatch_window =
            CreateWindowExW(0, DISPATCH_CLASS_NAME, nullptr, 0, 0, 0, 0, 0,
                            HWND_MESSAGE, nullptr, instance, this);
        if (!dispatch_window) {
            return ErrorCode::WINDOW_CREATION_FAILED;
        }
        window = CreateWindowExW(0, WINDOW_CLASS_NAME, L"ViewFerry",
                                 WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                 CW_USEDEFAULT, CW_USEDEFAULT, 640, 480,
                                 nullptr, nullptr, instance, this);
        if (!window) {
            return ErrorCode::WINDOW_CREATION_FAILED;
        }
        state = MainWindowsState::READY;
        return ErrorCode::SUCCESS;
    }

    ErrorCode MainWindows::Impl::handle_destroy_runtime() noexcept {
        if (active) {
            EndMenu();
            if (!finalizing) {
                return ErrorCode::INVALID_STATE;
            }
            // The C++ destructor cannot report a rejected teardown. Leave
            // native destruction to the outer pump after the callback returns.
            // The owner joins the thread before releasing any storage.
            state = MainWindowsState::DESTRUCTING;
            PostQuitMessage(0);
            return ErrorCode::SUCCESS;
        }
        if (state == MainWindowsState::DESTRUCTING) {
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
