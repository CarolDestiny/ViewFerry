// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    ErrorCode MainWindows::Impl::parent_bounds(
        const ObservationBinding& binding, LayoutRect& bounds) const noexcept {
        HWND parent_window = window;
        if (binding.parent != OBSERVATION_ROOT) {
            parent_window = nullptr;
            for (const auto& candidate : observation_bindings) {
                if (candidate.identity == binding.parent) {
                    if (candidate.control) {
                        parent_window = candidate.control->window;
                    }
                    break;
                }
            }
        }
        if (!parent_window || !binding.control) {
            return ErrorCode::INVALID_STATE;
        }
        RECT client = {};
        if (!GetClientRect(parent_window, &client)) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        bounds = {0, 0, client.right - client.left, client.bottom - client.top};
        return ErrorCode::SUCCESS;
    }

    void MainWindows::Impl::invalidate_window() noexcept {
        InvalidateRect(window, nullptr, FALSE);
    }

    bool MainWindows::Impl::local_thread() const noexcept {
        return GetCurrentThreadId() == thread_id;
    }

    bool MainWindows::Impl::dispatch_ready() const noexcept {
        return dispatch_window.load(std::memory_order_acquire) != nullptr;
    }

    bool MainWindows::Impl::native_enabled(
        const control_detail::Backend& target) const noexcept {
        return IsWindowEnabled(window) && target.window &&
               IsWindowEnabled(target.window) &&
               (GetWindowLongPtrW(target.window, GWL_STYLE) & WS_VISIBLE);
    }

    ErrorCode MainWindows::Impl::bind_control(Command& command) noexcept {
        const auto native_parent =
            command.parent ? command.parent->window : window;
        if (!native_parent) {
            return ErrorCode::INVALID_STATE;
        }
        return command.control->attach(*this, native_parent, command.parent);
    }

    void MainWindows::Impl::request_layout() noexcept {
        if (!layout_pending && window && state == MainWindowsState::READY) {
            layout_pending = PostMessageW(window, main_windows_detail::REFLOW,
                                          0, 0) != FALSE;
        }
    }

    void MainWindows::Impl::reset_render_targets() noexcept {
        for (auto& binding : observation_bindings) {
            if (!binding.control || !binding.control->window) {
                continue;
            }
            binding.control->release_d2d();
            InvalidateRect(binding.control->window, nullptr, FALSE);
        }
    }
}  // namespace view_ferry
