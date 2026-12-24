// SPDX-License-Identifier: Apache-2.0

#include "control_layout.hpp"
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

    ErrorCode MainWindows::Impl::apply_layout(
        ObservationBinding& binding,
        const LayoutConstraints& constraints) noexcept {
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
        const LayoutRect parent_rect = {0, 0, client.right - client.left,
                                        client.bottom - client.top};
        LayoutRect child_rect;
        LayoutScope scope(*this);
        const auto resolved = control_detail::resolve_child(
            binding.control->control, parent_rect, constraints, child_rect);
        if (resolved != ErrorCode::SUCCESS || child_rect.width <= 0 ||
            child_rect.height <= 0) {
            return resolved == ErrorCode::SUCCESS ? ErrorCode::INVALID_ARGUMENT
                                                  : resolved;
        }
        control_detail::Request size_request(
            &control_detail::Backend::set_size);
        size_request.size = {child_rect.width, child_rect.height};
        const auto sized = binding.control->set_size(size_request);
        if (sized != ErrorCode::SUCCESS) {
            return sized;
        }
        control_detail::Request position_request(
            &control_detail::Backend::set_position);
        position_request.position = {child_rect.x, child_rect.y};
        return binding.control->set_position(position_request);
    }

    ErrorCode MainWindows::Impl::reflow_children(
        control_detail::Backend* parent) noexcept {
        Activity guard(*this);
        ObservationIdentity parent_identity = OBSERVATION_ROOT;
        if (parent) {
            auto* parent_binding = find_observation_binding(parent);
            if (!parent_binding) {
                return ErrorCode::INVALID_STATE;
            }
            parent_identity = parent_binding->identity;
        }
        ErrorCode first_error = ErrorCode::SUCCESS;
        for (auto& binding : observation_bindings) {
            if (!binding.has_layout || binding.parent != parent_identity) {
                continue;
            }
            const auto result = apply_layout(binding, binding.layout_constraints);
            if (first_error == ErrorCode::SUCCESS &&
                result != ErrorCode::SUCCESS) {
                first_error = result;
            }
        }
        return first_error;
    }

    ErrorCode MainWindows::Impl::reflow_all() noexcept {
        if (reflowing_all) {
            return ErrorCode::INVALID_STATE;
        }
        Activity guard(*this);
        LayoutScope scope(*this);
        reflowing_all = true;
        ErrorCode first_error = ErrorCode::SUCCESS;
        // Registration is parent first. A child may need new text metrics
        // even when the parent's bounds have not changed.
        for (auto& binding : observation_bindings) {
            auto result =
                binding.has_layout
                    ? apply_layout(binding, binding.layout_constraints)
                    : ErrorCode::SUCCESS;
            if (result == ErrorCode::SUCCESS) {
                result = binding.control->layout();
            }
            if (first_error == ErrorCode::SUCCESS &&
                result != ErrorCode::SUCCESS) {
                first_error = result;
            }
        }
        reflowing_all = false;
        return first_error == ErrorCode::SUCCESS ? layout_error : first_error;
    }

    void MainWindows::Impl::request_layout() noexcept {
        if (!layout_pending && window && state == MainWindowsState::READY) {
            layout_pending = PostMessageW(window, main_windows_detail::REFLOW,
                                          0, 0) != FALSE;
        }
    }

    ErrorCode MainWindows::set_theme(const Theme& value) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        if (!valid_theme(value)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        Impl::Command command(Impl::CommandType::SET_THEME);
        command.input_theme = &value;
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::theme(Theme& result) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::QUERY_THEME);
        command.output_theme = &result;
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::Impl::change_theme(const Theme& value) noexcept {
        if (!window || state != MainWindowsState::READY) {
            return ErrorCode::WINDOW_CLOSING;
        }
        if (layout_depth || reflowing_all) {
            return ErrorCode::INVALID_STATE;
        }
        theme = value;
        for (auto& binding : observation_bindings) {
            binding.control->apply_theme(theme);
        }
        InvalidateRect(window, nullptr, FALSE);
        layout_error = ErrorCode::SUCCESS;
        return reflow_all();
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
            result = publish_property(backend, "enabled",
                                      backend.enabled ? "true" : "false");
            // Preserve the default six-property snapshot for older clients.
            if (result == ErrorCode::SUCCESS && backend.has_error) {
                result = publish_property(backend, "error", "true");
            }
            return result;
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
    ErrorCode MainWindows::set_layout(
        Control& control, const LayoutConstraints& constraints) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::SET_CONTROL_LAYOUT);
        command.control = control_detail::Backend::get(control);
        if (!command.control) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        command.layout_constraints = constraints;
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::clear_layout(Control& control) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::CLEAR_CONTROL_LAYOUT);
        command.control = control_detail::Backend::get(control);
        if (!command.control) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::relayout() noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::RELAYOUT);
        return impl_->post_and_wait(command);
    }

    void MainWindows::Impl::on_control_resized(
        control_detail::Backend& backend) noexcept {
        if (reflowing_all) {
            return;
        }
        auto result = backend.layout();
        if (result == ErrorCode::SUCCESS) {
            result = reflow_children(&backend);
        }
        if (layout_error == ErrorCode::SUCCESS && result != ErrorCode::SUCCESS) {
            layout_error = result;
        }
    }

    ErrorCode MainWindows::Impl::submit(
        control_detail::Backend& backend, control_detail::Request& request,
        std::unique_lock<std::mutex>& lock) noexcept {
        // A layout pass is one UI operation. A nested pump between measuring
        // and arranging could let another command mutate the child vector.
        if (GetCurrentThreadId() == thread_id && layout_depth) {
            lock.unlock();
            return backend.dispatch(*this, request);
        }
        Command command(CommandType::CONTROL_REQUEST);
        command.control = &backend;
        command.request = &request;
        return post_and_wait(command, &lock);
    }

    ErrorCode MainWindows::Impl::attach_child(
        control_detail::Backend& parent,
        control_detail::Backend& child) noexcept {
        if (layout_depth) {
            return ErrorCode::INVALID_STATE;
        }
        if (&parent == &child) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        Command command(CommandType::ATTACH_CONTROL);
        command.control = &child;
        command.parent = &parent;
        command.internal_tree_operation = true;
        return post_and_wait(command);
    }

    ErrorCode MainWindows::Impl::detach_child(
        control_detail::Backend& parent,
        control_detail::Backend& child) noexcept {
        if (layout_depth) {
            return ErrorCode::INVALID_STATE;
        }
        Command command(CommandType::DETACH_CONTROL);
        command.control = &child;
        command.internal_tree_operation = true;
        {
            std::lock_guard<std::mutex> lock(child.mutex);
            if (child.parent != &parent) {
                return ErrorCode::INVALID_STATE;
            }
            command.generation = child.generation;
        }
        return post_and_wait(command);
    }

    ErrorCode MainWindows::Impl::child_count(
        control_detail::Backend& parent, std::size_t& result) const noexcept {
        result = 0;
        for (const auto& binding : observation_bindings) {
            if (binding.parent != OBSERVATION_ROOT) {
                for (const auto& candidate : observation_bindings) {
                    if (candidate.control == &parent &&
                        candidate.identity == binding.parent) {
                        ++result;
                        break;
                    }
                }
            }
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode MainWindows::Impl::handle_control(Command& command) noexcept {
        if (state != MainWindowsState::READY || !window) {
            return ErrorCode::WINDOW_CLOSING;
        }
        if (command.type == CommandType::CONTROL_REQUEST) {
            return command.control->dispatch(*this, *command.request);
        }
        // Scope guards also cover protected container hooks. A callback
        // cannot invalidate an iterator in the current layout traversal.
        if (layout_depth || (active && !command.internal_tree_operation)) {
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
            const auto attached = command.control->attach(
                *this, native_parent, command.parent);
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
                ObservationBinding binding;
                binding.control = command.control;
                binding.identity = identity;
                binding.parent = observation_parent;
                observation_bindings.push_back(binding);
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
        if (command.type == CommandType::CLEAR_CONTROL_LAYOUT) {
            binding->layout_constraints = LayoutConstraints();
            binding->has_layout = false;
            return ErrorCode::SUCCESS;
        }
        if (command.type == CommandType::SET_CONTROL_LAYOUT) {
            const auto applied = apply_layout(*binding,
                                              command.layout_constraints);
            if (applied != ErrorCode::SUCCESS) {
                return applied;
            }
            binding->layout_constraints = command.layout_constraints;
            binding->has_layout = true;
            return ErrorCode::SUCCESS;
        }
        for (const auto& candidate : observation_bindings) {
            if (candidate.parent == binding->identity) {
                return ErrorCode::INVALID_STATE;
            }
        }
        const auto detached =
            command.control->detach(*this, command.generation);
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
