// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    ErrorCode MainWindows::attach(Control& control) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::ATTACH_CONTROL);
        command.control = control_detail::Backend::get(control);
        if (!command.control) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::detach(Control& control) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::DETACH_CONTROL);
        command.control = control_detail::Backend::get(control);
        if (!command.control) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::unique_lock<std::mutex> lock(command.control->mutex);
        command.generation = command.control->generation;
        return impl_->post_and_wait(command, &lock);
    }

    ErrorCode MainWindows::Impl::submit(
        control_detail::Backend& backend, control_detail::Request& request,
        std::unique_lock<std::mutex>& lock) noexcept {
        Command command(CommandType::CONTROL_REQUEST);
        command.control = &backend;
        command.request = &request;
        return post_and_wait(command, &lock);
    }

    ErrorCode MainWindows::Impl::handle_control(Command& command) noexcept {
        if (state != MainWindowsState::READY || !window) {
            return ErrorCode::WINDOW_CLOSING;
        }
        if (command.type == CommandType::CONTROL_REQUEST) {
            return command.control->dispatch(*this, *command.request);
        }
        if (active) {
            return ErrorCode::INVALID_STATE;
        }
        Activity guard(*this);
        if (command.type == CommandType::ATTACH_CONTROL) {
            return command.control->attach(*this, window);
        }
        return command.control->detach(*this, command.generation);
    }
}  // namespace view_ferry
