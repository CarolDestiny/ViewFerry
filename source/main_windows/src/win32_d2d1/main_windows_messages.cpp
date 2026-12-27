// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    namespace {
        thread_local bool on_ui_thread = false;

        bool bind_runtime(HWND hwnd, LPARAM parameter) noexcept {
            const auto* create =
                reinterpret_cast<const CREATESTRUCTW*>(parameter);
            SetLastError(ERROR_SUCCESS);
            return SetWindowLongPtrW(
                       hwnd, GWLP_USERDATA,
                       reinterpret_cast<LONG_PTR>(create->lpCreateParams)) ||
                   GetLastError() == ERROR_SUCCESS;
        }
    }  // namespace

    LRESULT CALLBACK MainWindows::Impl::window_proc(HWND hwnd, UINT message,
                                                    WPARAM w_param,
                                                    LPARAM l_param) noexcept {
        auto* impl =
            reinterpret_cast<Impl*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        switch (message) {
            case WM_NCCREATE: {
                if (!bind_runtime(hwnd, l_param)) {
                    return FALSE;
                }
                break;
            }
            case main_windows_detail::REFLOW:
                if (impl && impl->layout_pending) {
                    impl->layout_pending = false;
                    if (impl->state == MainWindowsState::READY) {
                        impl->layout_error = ErrorCode::SUCCESS;
                        impl->reflow_all();
                    }
                }
                return 0;
            case WM_MOUSEWHEEL:
                if (impl && impl->state == MainWindowsState::READY) {
                    control_detail::Host::Activity guard(*impl);
                    return control_detail::Backend::route_wheel(
                        *impl, hwnd, w_param, l_param, nullptr);
                }
                break;
            case WM_SHOWWINDOW:
            case WM_ENABLE:
                if (!w_param) {
                    // Hiding an ancestor need not send WM_SHOWWINDOW to its
                    // children. Cancel any pending keyboard or pointer gesture.
                    const auto focus = GetFocus();
                    const auto capture = GetCapture();
                    if (IsChild(hwnd, focus)) {
                        SendMessageW(focus, WM_CANCELMODE, 0, 0);
                    }
                    if (capture != focus && IsChild(hwnd, capture)) {
                        SendMessageW(capture, WM_CANCELMODE, 0, 0);
                    }
                }
                break;
            case WM_PAINT: {
                PAINTSTRUCT paint = {};
                const HDC dc = BeginPaint(hwnd, &paint);
                if (dc) {
                    const auto bg = impl ? impl->theme.background : 0xFFFFFF;
                    SetDCBrushColor(dc, RGB(bg >> 16, bg >> 8, bg));
                    FillRect(dc, &paint.rcPaint,
                             static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
                    EndPaint(hwnd, &paint);
                }
                return 0;
            }
            case WM_ERASEBKGND:
                // The parent paints uncovered pixels in WM_PAINT. Child
                // controls own their surfaces and do not need GDI erasing.
                return 1;
            case WM_ENTERSIZEMOVE:
                if (impl) {
                    impl->interactive_move = true;
                }
                break;
            case WM_SIZE:
                if (impl) {
                    impl->layout_error = ErrorCode::SUCCESS;
                    impl->reflow_children(nullptr);
                    // SetWindowPos invalidates controls whose geometry
                    // changed. Only the uncovered parent surface needs a
                    // separate invalidation here.
                    RedrawWindow(hwnd, nullptr, nullptr,
                                 RDW_INVALIDATE | RDW_NOERASE);
                }
                break;
            case WM_EXITSIZEMOVE:
                if (impl) {
                    impl->interactive_move = false;
                }
                // Preserve pending damage. Each target switches modes when
                // its next paint runs.
                break;
            case WM_DPICHANGED:
                if (impl) {
                    // Keep the public coordinate policy stable. Recreate
                    // target resources for the new monitor DPI and let the
                    // existing layout values repaint in the active client
                    // coordinate space.
                    impl->reset_render_targets();
                    impl->layout_error = ErrorCode::SUCCESS;
                    impl->reflow_all();
                }
                break;
            case WM_CLOSE:
                if (impl) {
                    impl->handle_close_window();
                    return 0;
                }
                break;
            case WM_DESTROY:
                if (impl) {
                    impl->on_window_destroyed();
                }
                return 0;
            case WM_NCDESTROY: {
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
                const auto result =
                    DefWindowProcW(hwnd, message, w_param, l_param);
                if (impl) {
                    // WM_DESTROY runs parent first. Only now have all child
                    // callbacks returned and the native bindings gone away.
                    impl->d2d_factory.Reset();
                    std::lock_guard<std::mutex> lock(impl->mutex);
                    impl->window_closed = true;
                    impl->closed_condition.notify_all();
                }
                return result;
            }
        }
        return DefWindowProcW(hwnd, message, w_param, l_param);
    }

    void MainWindows::Impl::dispatch(MSG& message) noexcept {
        if (window &&
            (message.hwnd == window || IsChild(window, message.hwnd)) &&
            (message.message == WM_KEYDOWN || message.message == WM_KEYUP) &&
            message.wParam == VK_TAB) {
            if (message.message == WM_KEYDOWN && message.hwnd == GetFocus() &&
                IsWindowEnabled(window) && IsWindowVisible(window)) {
                control_detail::Host::Activity guard(*this);
                move_tab_focus(message.hwnd);
            }
            return;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    void MainWindows::Impl::move_tab_focus(HWND focus) noexcept {
        const auto count = observation_bindings.size();
        bool reverse = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        std::size_t index = count;
        for (std::size_t i = 0; i < count; ++i) {
            const auto& candidate = *observation_bindings[i].control;
            if (candidate.window == focus) {
                // Directed keyboard messages can leave the queue state
                // unchanged. The focused control also tracks its own keys.
                reverse = reverse || candidate.shift_down;
                index = i;
                break;
            }
        }
        if (index == count && reverse) {
            index = 0;
        }
        for (std::size_t visited = 0; visited < count; ++visited) {
            index = reverse ? (index == 0 ? count - 1 : index - 1)
                            : (index >= count - 1 ? 0 : index + 1);
            auto& candidate = *observation_bindings[index].control;
            if (candidate.accepts_input() &&
                (GetWindowLongPtrW(candidate.window, GWL_STYLE) & WS_TABSTOP)) {
                SetFocus(candidate.window);
                return;
            }
        }
    }

    LRESULT CALLBACK MainWindows::Impl::dispatch_proc(HWND hwnd, UINT message,
                                                      WPARAM w_param,
                                                      LPARAM l_param) noexcept {
        if (message == WM_NCCREATE) {
            if (!bind_runtime(hwnd, l_param)) {
                return FALSE;
            }
        } else if (message == main_windows_detail::DISPATCH_COMMAND) {
            auto* impl =
                reinterpret_cast<Impl*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            if (impl) {
                impl->dispatch_next();
            }
            return 0;
        } else if (message == WM_CLOSE) {
            // The dispatch window belongs to the loop, not to the user.
            return 0;
        }
        return DefWindowProcW(hwnd, message, w_param, l_param);
    }

    void MainWindows::Impl::dispatch_next() noexcept {
        Command* command = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (!head) {
                return;
            }
            command = head;
            head = command->next;
            if (!head) {
                tail = nullptr;
            }
        }
        // A callback may reenter the pump. Remove exactly one command per
        // wake and release the queue lock before invoking application code.
        dispatch_command(*command);
    }

    void MainWindows::Impl::stop_dispatch() noexcept {
        Command* pending = nullptr;
        HWND target = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex);
            target = dispatch_window;
            dispatch_window = nullptr;
            pending = head;
            head = tail = nullptr;
        }
        // An unexpected WM_QUIT can precede accepted requests. The messages
        // carry no borrowed addresses, so stale wakes are harmless.
        while (pending) {
            auto* command = pending;
            pending = command->next;
            command->finish(command->type == CommandType::NEED_DESTROY_RUNTIME
                                ? ErrorCode::SUCCESS
                                : ErrorCode::WINDOW_CLOSING);
        }
        if (target) {
            DestroyWindow(target);
        }
    }

    ErrorCode MainWindows::Impl::post_and_wait(
        Command& command, std::unique_lock<std::mutex>* route) noexcept {
        const bool local = GetCurrentThreadId() == thread_id;
        if (on_ui_thread && !local) {
            return ErrorCode::INVALID_STATE;
        }
        {
            // Do not accept work behind the command that ends the loop.
            std::lock_guard<std::mutex> lock(mutex);
            if (!dispatch_window) {
                // The loop is already exiting. The owner can still join it.
                return command.type == CommandType::NEED_DESTROY_RUNTIME
                           ? ErrorCode::SUCCESS
                           : ErrorCode::WINDOW_CLOSING;
            }
            if (stopping) {
                return ErrorCode::WINDOW_CLOSING;
            }
            // A Win32 modal loop dispatches HWND messages but can discard
            // thread messages. Keep the target alive across visible closure.
            if (!PostMessageW(dispatch_window,
                              main_windows_detail::DISPATCH_COMMAND, 0, 0)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            if (tail) {
                tail->next = &command;
            } else {
                head = &command;
            }
            tail = &command;
            if (command.type == CommandType::NEED_DESTROY_RUNTIME) {
                stopping = true;
            }
        }
        if (route) {
            route->unlock();
        }
        if (local) {
            // Even a callback on this thread must respect queued requests.
            while (!command.complete) {
                MSG message = {};
                const auto status = GetMessageW(&message, nullptr, 0, 0);
                if (status <= 0) {
                    stop_dispatch();
                    PostQuitMessage(static_cast<int>(message.wParam));
                    break;
                }
                dispatch(message);
            }
        } else {
            std::unique_lock<std::mutex> lock(command.mutex);
            command.condition.wait(lock,
                                   [&command] { return command.complete; });
        }
        return command.result;
    }

    DWORD WINAPI MainWindows::Impl::thread_main(void* parameter) noexcept {
        on_ui_thread = true;
        auto& impl = *static_cast<Impl*>(parameter);
        impl.thread_id = GetCurrentThreadId();
        const auto created = impl.handle_create_window();
        {
            std::lock_guard<std::mutex> lock(impl.mutex);
            impl.startup = created;
            impl.started = true;
        }
        impl.startup_condition.notify_one();
        if (created == ErrorCode::SUCCESS) {
            MSG message = {};
            while (impl.state != MainWindowsState::DESTRUCTING &&
                   GetMessageW(&message, nullptr, 0, 0) > 0) {
                impl.dispatch(message);
            }
        }
        impl.stop_dispatch();
        if (impl.window) {
            DestroyWindow(impl.window);
        }
        impl.d2d_factory.Reset();
        {
            std::lock_guard<std::mutex> lock(impl.mutex);
            impl.state = MainWindowsState::STOPPED;
            impl.thread_exited = true;
            if (!impl.window) {
                impl.window_closed = true;
            }
        }
        impl.closed_condition.notify_all();
        return 0;
    }
}  // namespace view_ferry
