// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    MainWindows::Impl::~Impl() noexcept {
        if (thread) {
            CloseHandle(thread);
        }
    }

    ErrorCode MainWindows::Impl::start_thread() noexcept {
        thread = CreateThread(nullptr, 0, thread_main, this, 0, nullptr);
        if (!thread) {
            return ErrorCode::THREAD_START_FAILED;
        }
        std::unique_lock<std::mutex> lock(mutex);
        startup_condition.wait(lock, [this] { return started; });
        lock.unlock();
        if (startup != ErrorCode::SUCCESS) {
            WaitForSingleObject(thread, INFINITE);
        }
        return startup;
    }

    ErrorCode MainWindows::join() noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        if (GetCurrentThreadId() == impl_->thread_id) {
            return ErrorCode::SELF_JOIN;
        }
        return WaitForSingleObject(impl_->thread, INFINITE) == WAIT_OBJECT_0
                   ? ErrorCode::SUCCESS
                   : ErrorCode::THREAD_JOIN_FAILED;
    }

    bool MainWindows::is_on_ui_thread() const noexcept {
        return impl_ && GetCurrentThreadId() == impl_->thread_id;
    }
}  // namespace view_ferry
