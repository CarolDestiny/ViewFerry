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

    ErrorCode MainWindows::Impl::publish_property(
        control_detail::Backend& backend, const char* name,
        const std::string& value) noexcept {
        if (!name || !name[0]) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        auto* binding = find_observation_binding(&backend);
        if (!binding) {
            return ErrorCode::SUCCESS;
        }
        ObservationChange change;
        return observation.set_property(binding->identity, name, value, change);
    }

    ErrorCode MainWindows::Impl::publish_action(
        control_detail::Backend& backend, const char* action) noexcept {
        if (!action || !action[0]) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        auto* binding = find_observation_binding(&backend);
        if (!binding) {
            return ErrorCode::SUCCESS;
        }
        ObservationChange change;
        return observation.record_action(binding->identity, action, change);
    }

    ErrorCode MainWindows::Impl::publish_initial_properties(
        control_detail::Backend& backend) noexcept {
        try {
            auto result = publish_property(backend, "x",
                                           std::to_string(backend.position.x));
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            result = publish_property(backend, "y",
                                      std::to_string(backend.position.y));
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            result = publish_property(backend, "width",
                                      std::to_string(backend.size.width));
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            result = publish_property(backend, "height",
                                      std::to_string(backend.size.height));
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            result = publish_property(backend, "visible",
                                      backend.visible ? "true" : "false");
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            return publish_property(backend, "enabled",
                                    backend.enabled ? "true" : "false");
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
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

    ErrorCode MainWindows::attach(Control& control, Control& parent) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::ATTACH_CONTROL);
        command.control = control_detail::Backend::get(control);
        command.parent = control_detail::Backend::get(parent);
        if (!command.control || !command.parent) {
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
            HWND native_parent = window;
            ObservationIdentity observation_parent = OBSERVATION_ROOT;
            if (command.parent) {
                auto* parent_binding = find_observation_binding(command.parent);
                if (!parent_binding || !command.parent->window) {
                    return ErrorCode::INVALID_STATE;
                }
                native_parent = command.parent->window;
                observation_parent = parent_binding->identity;
            }
            const auto attached = command.control->attach(*this, native_parent);
            if (attached != ErrorCode::SUCCESS) {
                return attached;
            }
            ObservationIdentity identity = OBSERVATION_ROOT;
            ObservationChange change;
            const auto observed = observation.attach(
                observation_parent, command.control->control.observation_type(),
                identity, change);
            if (observed != ErrorCode::SUCCESS) {
                command.control->detach(*this, command.control->generation);
                return observed;
            }
            try {
                observation_bindings.push_back(
                    {command.control, identity, observation_parent});
            } catch (...) {
                ObservationChange rollback;
                observation.detach(identity, rollback);
                command.control->detach(*this, command.control->generation);
                return ErrorCode::OUT_OF_MEMORY;
            }
            const auto initial = publish_initial_properties(*command.control);
            if (initial != ErrorCode::SUCCESS) {
                ObservationChange rollback;
                observation.detach(identity, rollback);
                observation_bindings.pop_back();
                command.control->detach(*this, command.control->generation);
                return initial;
            }
            const auto observed_initial =
                command.control->notify_observation_attached();
            if (observed_initial != ErrorCode::SUCCESS) {
                ObservationChange rollback;
                observation.detach(identity, rollback);
                observation_bindings.pop_back();
                command.control->detach(*this, command.control->generation);
                return observed_initial;
            }
            return ErrorCode::SUCCESS;
        }
        auto* binding = find_observation_binding(command.control);
        if (!binding) {
            return ErrorCode::INVALID_STATE;
        }
        for (const auto& candidate : observation_bindings) {
            if (candidate.parent == binding->identity) {
                return ErrorCode::INVALID_STATE;
            }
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
