// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    namespace {
        thread_local bool on_ui_thread = false;
    }

    ErrorCode MainWindows::Impl::handle_command(Command& command) noexcept {
        switch (command.type) {
            case CommandType::NEED_CREATE_WINDOW:
                return handle_create_window();
            case CommandType::NEED_DESTROY_RUNTIME:
                return handle_destroy_runtime();
            case CommandType::NEED_CLOSE_WINDOW:
                return handle_close_window();
            case CommandType::SET_VISIBILITY:
                return handle_set_visibility(command.visible);
            case CommandType::QUERY_VISIBILITY:
                return handle_query_visibility(command.visible);
            case CommandType::SET_TITLE:
            case CommandType::QUERY_TITLE:
                return handle_title(command);
            case CommandType::SET_POSITION:
            case CommandType::QUERY_POSITION:
            case CommandType::SET_SIZE:
            case CommandType::QUERY_SIZE:
                return handle_geometry(command);
            case CommandType::QUERY_STATE:
                return handle_query_state(command.state_result);
            case CommandType::QUERY_OBSERVATION_SNAPSHOT:
            case CommandType::QUERY_OBSERVATION_SUBSCRIBE:
            case CommandType::QUERY_OBSERVATION_CHANGES:
            case CommandType::QUERY_OBSERVATION_PREPARE:
                return handle_observation(command);
            case CommandType::INTERACT:
                return handle_interaction(*command.access, *command.interaction,
                                          *command.interaction_result);
            case CommandType::SET_THEME:
                return change_theme(*command.input_theme);
            case CommandType::QUERY_THEME:
                if (!window || state != MainWindowsState::READY) {
                    return ErrorCode::WINDOW_CLOSING;
                }
                *command.output_theme = theme;
                return ErrorCode::SUCCESS;
            case CommandType::RELAYOUT:
                layout_error = ErrorCode::SUCCESS;
                return reflow_all();
            case CommandType::ATTACH_CONTROL:
            case CommandType::DETACH_CONTROL:
            case CommandType::SET_CONTROL_LAYOUT:
            case CommandType::CLEAR_CONTROL_LAYOUT:
            case CommandType::CONTROL_REQUEST:
                return handle_control(command);
        }
        return ErrorCode::INVALID_STATE;
    }

    ErrorCode MainWindows::Impl::handle_observation(
        Command& command) const noexcept {
        if (command.type == CommandType::QUERY_OBSERVATION_SNAPSHOT) {
            if (!command.output_observation) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            return observation.snapshot(*command.output_observation);
        }
        if (command.type == CommandType::QUERY_OBSERVATION_SUBSCRIBE) {
            if (!command.output_observation ||
                !command.output_observation_cursor) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            return observation.subscribe(*command.output_observation,
                                         *command.output_observation_cursor);
        }
        if (command.type == CommandType::QUERY_OBSERVATION_PREPARE) {
            return prepare_observation(command);
        }
        if (!command.output_changes) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        return observation.changes_since(command.observation_after,
                                         *command.output_changes);
    }

    void MainWindows::Impl::dispatch_command(Command& command) noexcept {
        const auto result = handle_command(command);
        std::lock_guard<std::mutex> lock(command.mutex);
        command.result = result;
        command.complete = true;
        command.condition.notify_one();
    }

    LRESULT CALLBACK MainWindows::Impl::window_proc(HWND hwnd, UINT message,
                                                    WPARAM w_param,
                                                    LPARAM l_param) noexcept {
        auto* impl =
            reinterpret_cast<Impl*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        switch (message) {
            case WM_NCCREATE: {
                const auto* create =
                    reinterpret_cast<const CREATESTRUCTW*>(l_param);
                SetWindowLongPtrW(
                    hwnd, GWLP_USERDATA,
                    reinterpret_cast<LONG_PTR>(create->lpCreateParams));
                break;
            }
            case main_windows_detail::DISPATCH_COMMAND: {
                if (impl && l_param) {
                    impl->dispatch_command(
                        *reinterpret_cast<Command*>(l_param));
                    return 0;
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
                // Repaint the descendants once so targets created for the
                // interactive loop switch back to normal presentation.
                RedrawWindow(hwnd, nullptr, nullptr,
                             RDW_INVALIDATE | RDW_NOERASE | RDW_ALLCHILDREN);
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
        }
        return DefWindowProcW(hwnd, message, w_param, l_param);
    }

    void MainWindows::Impl::dispatch(MSG& message) noexcept {
        if (!message.hwnd &&
            message.message == main_windows_detail::DISPATCH_COMMAND) {
            auto* command = reinterpret_cast<Command*>(message.lParam);
            if (!command) {
                return;
            }
            dispatch_command(*command);
            return;
        }
        if (window &&
            (message.hwnd == window || IsChild(window, message.hwnd)) &&
            (message.message == WM_KEYDOWN || message.message == WM_KEYUP) &&
            message.wParam == VK_TAB) {
            if (message.message == WM_KEYDOWN && message.hwnd == GetFocus() &&
                IsWindowEnabled(window) && IsWindowVisible(window)) {
                const bool reverse = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                control_detail::Host::Activity guard(*this);
                move_tab_focus(message.hwnd, reverse);
            }
            return;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    void MainWindows::Impl::move_tab_focus(HWND focus, bool reverse) noexcept {
        const auto count = observation_bindings.size();
        std::size_t index = reverse ? 0 : count;
        for (std::size_t i = 0; i < count; ++i) {
            if (observation_bindings[i].control->window == focus) {
                index = i;
                break;
            }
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

    ErrorCode MainWindows::Impl::post_and_wait(
        Command& command, std::unique_lock<std::mutex>* route) noexcept {
        const bool local = GetCurrentThreadId() == thread_id;
        if (on_ui_thread && !local) {
            return ErrorCode::INVALID_STATE;
        }
        {
            // Do not accept work behind the command that ends the loop.
            std::lock_guard<std::mutex> lock(mutex);
            if (stopping) {
                return ErrorCode::WINDOW_CLOSING;
            }
            // Control updates originate from worker threads while the native
            // window may be inside its modal move/size loop. Window-targeted
            // messages also keep observation batches flowing in that loop.
            // A viewer also polls lifecycle and size during native drags.
            const auto target =
                (command.type == CommandType::CONTROL_REQUEST ||
                 command.type == CommandType::SET_THEME ||
                 command.type == CommandType::QUERY_THEME ||
                 command.type == CommandType::QUERY_STATE ||
                 command.type == CommandType::QUERY_SIZE ||
                 command.type == CommandType::INTERACT ||
                 command.type == CommandType::QUERY_OBSERVATION_PREPARE)
                    ? dispatch_window.load(std::memory_order_acquire)
                    : nullptr;
            const auto posted = target
                                    ? PostMessageW(
                                          target,
                                          main_windows_detail::DISPATCH_COMMAND,
                                          0,
                                          reinterpret_cast<LPARAM>(&command))
                                    : PostThreadMessageW(
                                          thread_id,
                                          main_windows_detail::DISPATCH_COMMAND,
                                          0,
                                          reinterpret_cast<LPARAM>(&command));
            if (!posted) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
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
                    if (status == 0) {
                        PostQuitMessage(static_cast<int>(message.wParam));
                    }
                    return ErrorCode::WINDOW_OPERATION_FAILED;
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
        MSG message = {};
        PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE);
        {
            std::lock_guard<std::mutex> lock(impl.mutex);
            impl.thread_id = GetCurrentThreadId();
            impl.loop_ready = true;
            impl.startup_condition.notify_one();
        }
        while (GetMessageW(&message, nullptr, 0, 0) > 0) {
            impl.dispatch(message);
        }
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
