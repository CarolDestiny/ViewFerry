// SPDX-License-Identifier: Apache-2.0

#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <memory>
#include <new>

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
                // The consumer acquires this mutex before taking the list.
                // Wake only on an empty-to-nonempty transition.
                while (eventfd_write(wake, 1) != 0) {
                    if (errno != EINTR) {
                        return ErrorCode::WINDOW_OPERATION_FAILED;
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

    void MainWindows::Impl::run_loop() noexcept {
        for (;;) {
            // Take a bounded batch. Workers arriving during dispatch wake the
            // next iteration, even when the X server has no events pending.
            Command* batch = nullptr;
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (head) {
                    eventfd_t count;
                    while (eventfd_read(wake, &count) < 0 && errno == EINTR) {
                    }
                    batch = head;
                    head = tail = nullptr;
                }
            }
            while (batch) {
                auto* command = batch;
                batch = command->next;
                dispatch_command(*command);
                // The caller may have destroyed the command by now.
                if (state == MainWindowsState::DESTRUCTING) {
                    return;
                }
            }

            unsigned budget = 64;
            while (window && budget) {
                auto* event = xcb_poll_for_event(connection);
                if (!event) {
                    break;
                }
                handle_event(*event);
                std::free(event);
                --budget;
            }
            if (window && xcb_connection_has_error(connection)) {
                on_window_destroyed();
            }
            if (window && layout_pending) {
                layout_pending = false;
                layout_error = ErrorCode::SUCCESS;
                reflow_all();
            }
            if (window && visible && dirty) {
                paint();
            }
            if (!budget || (window && (layout_pending || (visible && dirty)))) {
                continue;
            }
            // A synchronous X request or paint can have queued an event in
            // libxcb without leaving the socket readable.
            if (window) {
                xcb_flush(connection);
                if (auto* event = xcb_poll_for_queued_event(connection)) {
                    handle_event(*event);
                    std::free(event);
                    continue;
                }
                if (xcb_connection_has_error(connection)) {
                    on_window_destroyed();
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
