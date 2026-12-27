// SPDX-License-Identifier: Apache-2.0

#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <memory>
#include <new>
#include <utility>

#include "main_windows_impl.hpp"

namespace view_ferry {
    namespace {
        thread_local bool on_ui_thread = false;
    }

    MainWindows::Impl::~Impl() noexcept {
        if (wake >= 0) {
            ::close(wake);
        }
    }

    ErrorCode MainWindows::construct() noexcept {
        if (impl_) {
            return ErrorCode::ALREADY_CONSTRUCTED;
        }
        std::unique_ptr<Impl> impl(new (std::nothrow) Impl);
        if (!impl) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto result = impl->start_thread();
        if (result == ErrorCode::SUCCESS) {
            impl_ = impl.release();
        }
        return result;
    }

    ErrorCode MainWindows::Impl::start_thread() noexcept {
        wake = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
        if (wake < 0) {
            return ErrorCode::THREAD_START_FAILED;
        }
        try {
            thread = std::thread(&Impl::thread_main, this);
        } catch (...) {
            return ErrorCode::THREAD_START_FAILED;
        }
        std::unique_lock<std::mutex> lock(mutex);
        startup_condition.wait(lock, [this] { return started; });
        lock.unlock();
        if (startup != ErrorCode::SUCCESS) {
            thread.join();
        }
        return startup;
    }

    bool MainWindows::Impl::local_thread() const noexcept {
        return std::this_thread::get_id() == thread.get_id();
    }

    bool MainWindows::is_on_ui_thread() const noexcept {
        return impl_ && impl_->local_thread();
    }

    ErrorCode MainWindows::join() noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        if (is_on_ui_thread()) {
            return ErrorCode::SELF_JOIN;
        }
        try {
            if (impl_->thread.joinable()) {
                impl_->thread.join();
            }
        } catch (...) {
            return ErrorCode::THREAD_JOIN_FAILED;
        }
        return ErrorCode::SUCCESS;
    }

    std::uint64_t MainWindows::Impl::model_refresh_identity(
        Backend& backend) noexcept {
        const auto* binding = find_observation_binding(&backend);
        return binding ? binding->identity : OBSERVATION_ROOT;
    }

    bool MainWindows::Impl::post_control_refresh(
        std::uint64_t identity) noexcept {
        std::lock_guard<std::mutex> lock(mutex);
        if (stopping || identity == OBSERVATION_ROOT) {
            return false;
        }
        const bool notify = !head && model_refreshes.empty();
        try {
            model_refreshes.push_back(identity);
        } catch (...) {
            return false;
        }
        if (notify) {
            while (eventfd_write(wake, 1) != 0) {
                if (errno == EAGAIN) {
                    break;
                }
                if (errno != EINTR) {
                    model_refreshes.pop_back();
                    return false;
                }
            }
        }
        return true;
    }

    void MainWindows::Impl::process_control_refresh(
        std::uint64_t identity) noexcept {
        for (const auto& binding : observation_bindings) {
            if (binding.identity != identity) {
                continue;
            }
            auto& backend = *binding.control;
            if (backend.ready && !backend.destroying &&
                backend.refresh_from_model) {
                control_detail::Host::Activity activity(*this);
                backend.refresh_from_model(backend.control);
            }
            return;
        }
    }

    ErrorCode MainWindows::Impl::post_and_wait(
        Command& command, std::unique_lock<std::mutex>* route) noexcept {
        if (on_ui_thread) {
            if (!local_thread()) {
                return ErrorCode::INVALID_STATE;
            }
            if (route) {
                route->unlock();
            }
            // A local callback must never block its own event loop.
            return handle_command(command);
        }
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (stopping) {
                return ErrorCode::WINDOW_CLOSING;
            }
            if (tail) {
                tail->next = &command;
            } else {
                // Both queues share the wake. Keep it readable until both
                // are empty, including while a modal callback pumps events.
                if (model_refreshes.empty()) {
                    while (eventfd_write(wake, 1) != 0) {
                        if (errno != EINTR) {
                            return ErrorCode::WINDOW_OPERATION_FAILED;
                        }
                    }
                }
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
        std::unique_lock<std::mutex> lock(command.mutex);
        command.condition.wait(lock, [&command] { return command.complete; });
        return command.result;
    }

    void MainWindows::Impl::thread_main() noexcept {
        on_ui_thread = true;
        const auto created = handle_create_window();
        {
            std::lock_guard<std::mutex> lock(mutex);
            startup = created;
            started = true;
        }
        startup_condition.notify_one();
        if (created == ErrorCode::SUCCESS) {
            run_loop();
        }
        release_native();
        {
            std::lock_guard<std::mutex> lock(mutex);
            state = MainWindowsState::STOPPED;
            thread_exited = true;
        }
        closed_condition.notify_all();
    }

    void MainWindows::Impl::request_native_close(bool destroyed) noexcept {
        if (popup) {
            // The anchor is still on the callback stack. Do not release
            // its tree or X connection from a nested menu dispatch.
            close_pending = true;
            native_destroyed = destroyed;
            return;
        }
        if (destroyed) {
            window = XCB_NONE;
        }
        on_window_destroyed();
    }

    bool MainWindows::Impl::dispatch_native_event(bool queued_only) noexcept {
        auto event = std::move(next_event);
        if (!event) {
            event.reset(queued_only ? xcb_poll_for_queued_event(connection)
                                    : xcb_poll_for_event(connection));
        }
        if (!event) {
            return false;
        }
        bool repeat = false;
        if ((event->response_type & 0x7f) == XCB_KEY_RELEASE) {
            const auto& release =
                reinterpret_cast<const xcb_key_release_event_t&>(*event);
            if (release.time != XCB_CURRENT_TIME) {
                // Classic X11 repeat is an adjacent release/press pair. Keep
                // the lookahead shared with any modal pump entered by a
                // callback.
                next_event.reset(xcb_poll_for_event(connection));
                if (next_event &&
                    (next_event->response_type & 0x7f) == XCB_KEY_PRESS) {
                    const auto& press =
                        reinterpret_cast<const xcb_key_press_event_t&>(
                            *next_event);
                    repeat = release.time == press.time &&
                             release.detail == press.detail &&
                             release.event == press.event &&
                             (release.response_type & 0x80) ==
                                 (press.response_type & 0x80);
                    if (repeat) {
                        event = std::move(next_event);
                    }
                }
            }
        }
        handle_event(*event, repeat);
        return true;
    }

    void MainWindows::Impl::run_loop() noexcept {
        for (;;) {
            // A modal control may enter this same pump. Keep all unstarted
            // requests in the shared FIFO and leave its wake readable until
            // the last entry is taken. Bound both sides to avoid starvation.
            unsigned commands = 64;
            while (commands && !close_pending) {
                if (popup && finish_modal()) {
                    return;
                }
                Command* command = nullptr;
                auto refresh = OBSERVATION_ROOT;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    // Alternate when both sources are busy. A stream of
                    // synchronous queries must not starve model notifications.
                    if (head &&
                        (model_refreshes.empty() || commands % 2 == 0)) {
                        if (popup &&
                            (head->type == CommandType::NEED_CLOSE_WINDOW ||
                             head->type == CommandType::NEED_DESTROY_RUNTIME)) {
                            // Unwind before acknowledging the request.
                            return;
                        }
                        command = head;
                        head = command->next;
                        if (!head) {
                            tail = nullptr;
                        }
                    } else if (!model_refreshes.empty()) {
                        refresh = model_refreshes.front();
                        model_refreshes.erase(model_refreshes.begin());
                    } else {
                        break;
                    }
                    if (!head && model_refreshes.empty()) {
                        eventfd_t count;
                        while (eventfd_read(wake, &count) < 0 &&
                               errno == EINTR) {
                        }
                    }
                }
                if (command) {
                    dispatch_command(*command);
                } else {
                    process_control_refresh(refresh);
                }
                // The caller may have destroyed its command by now.
                if (state == MainWindowsState::DESTRUCTING) {
                    return;
                }
                --commands;
            }
            if (popup && finish_modal()) {
                return;
            }
            if (close_pending) {
                close_pending = false;
                request_native_close(native_destroyed);
                continue;
            }

            unsigned budget = 64;
            while (window && budget && dispatch_native_event(false)) {
                --budget;
                if (close_pending || (popup && finish_modal())) {
                    break;
                }
            }
            if (popup && finish_modal()) {
                return;
            }
            if (close_pending) {
                continue;
            }
            if (window && xcb_connection_has_error(connection)) {
                request_native_close(true);
                continue;
            }
            if (window && layout_pending) {
                layout_pending = false;
                layout_error = ErrorCode::SUCCESS;
                reflow_all();
            }
            if (window && visible && dirty) {
                paint();
            }
            if (popup && finish_modal()) {
                return;
            }
            if (!budget || !commands ||
                (window && (layout_pending || (visible && dirty)))) {
                continue;
            }
            // A synchronous X request or paint can have queued an event in
            // libxcb without leaving the socket readable.
            if (window) {
                xcb_flush(connection);
                if (dispatch_native_event(true)) {
                    continue;
                }
                if (xcb_connection_has_error(connection)) {
                    request_native_close(true);
                    continue;
                }
            }
            pollfd fds[] = {
                {wake, POLLIN, 0},
                {window ? xcb_get_file_descriptor(connection) : -1, POLLIN, 0}};
            while (::poll(fds, 2, -1) < 0 && errno == EINTR) {
            }
        }
    }
}  // namespace view_ferry
