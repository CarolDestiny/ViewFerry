// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    MainWindows::Impl::ObservationBinding*
    MainWindows::Impl::find_observation_binding(
        control_detail::Backend* control) noexcept {
        for (auto& binding : observation_bindings) {
            if (binding.control == control) {
                return &binding;
            }
        }
        return nullptr;
    }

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
            if (find_observation_binding(command.control)) {
                return ErrorCode::INVALID_STATE;
            }
            const auto attached = command.control->attach(*this, window);
            if (attached != ErrorCode::SUCCESS) {
                return attached;
            }
            ObservationIdentity identity = OBSERVATION_ROOT;
            ObservationChange change;
            const auto observed = observation.attach(
                OBSERVATION_ROOT, command.control->control.observation_type(),
                identity, change);
            if (observed != ErrorCode::SUCCESS) {
                command.control->detach(*this, command.control->generation);
                return observed;
            }
            try {
                observation_bindings.push_back({command.control, identity});
            } catch (...) {
                ObservationChange rollback;
                observation.detach(identity, rollback);
                command.control->detach(*this, command.control->generation);
                return ErrorCode::OUT_OF_MEMORY;
            }
            return ErrorCode::SUCCESS;
        }
        auto* binding = find_observation_binding(command.control);
        if (!binding) {
            return ErrorCode::INVALID_STATE;
        }
        const auto detached = command.control->detach(*this, command.generation);
        if (detached != ErrorCode::SUCCESS) {
            return detached;
        }
        ObservationChange change;
        const auto observed = observation.detach(binding->identity, change);
        if (observed != ErrorCode::SUCCESS) {
            return observed;
        }
        for (auto it = observation_bindings.begin();
             it != observation_bindings.end(); ++it) {
            if (it->control == command.control) {
                observation_bindings.erase(it);
                break;
            }
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
