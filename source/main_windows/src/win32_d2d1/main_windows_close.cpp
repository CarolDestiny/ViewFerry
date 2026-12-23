// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    ErrorCode MainWindows::close() noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::NEED_CLOSE_WINDOW);
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::wait_closed() const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        if (GetCurrentThreadId() == impl_->thread_id) {
            return ErrorCode::SELF_JOIN;
        }
        std::unique_lock<std::mutex> lock(impl_->mutex);
        impl_->closed_condition.wait(lock, [this] {
            return impl_->window_closed || impl_->thread_exited;
        });
        return ErrorCode::SUCCESS;
    }

    ErrorCode MainWindows::Impl::handle_close_window() noexcept {
        if (state == MainWindowsState::CLOSING ||
            state == MainWindowsState::STOPPED) {
            return ErrorCode::WINDOW_CLOSING;
        }
        if (state != MainWindowsState::READY || !window) {
            return ErrorCode::INVALID_STATE;
        }
        if (active) {
            return ErrorCode::INVALID_STATE;
        }
        state = MainWindowsState::CLOSING;
        if (!DestroyWindow(window)) {
            state = MainWindowsState::READY;
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        return ErrorCode::SUCCESS;
    }

    void MainWindows::Impl::on_window_destroyed() noexcept {
        HWND destroyed_window = nullptr;
        {
            // Stop new worker requests from targeting a window that is being
            // destroyed. Requests already posted to this HWND are drained
            // below and complete with the closing state.
            std::lock_guard<std::mutex> lock(mutex);
            destroyed_window = window;
            dispatch_window.store(nullptr, std::memory_order_release);
        }
        if (destroyed_window) {
            MSG pending = {};
            while (PeekMessageW(&pending, destroyed_window,
                                main_windows_detail::DISPATCH_COMMAND,
                                main_windows_detail::DISPATCH_COMMAND,
                                PM_REMOVE)) {
                if (pending.lParam) {
                    dispatch_command(
                        *reinterpret_cast<Command*>(pending.lParam));
                }
            }
        }
        window = nullptr;
        for (const auto& binding : observation_bindings) {
            ObservationChange change;
            observation.detach(binding.identity, change);
        }
        observation_bindings.clear();
        if (state == MainWindowsState::READY) {
            state = MainWindowsState::CLOSING;
        }
        {
            std::lock_guard<std::mutex> lock(mutex);
            window_closed = true;
        }
        closed_condition.notify_all();
    }
}  // namespace view_ferry
