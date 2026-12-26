// SPDX-License-Identifier: Apache-2.0

#include <limits>

#include "main_windows_impl.hpp"

namespace view_ferry {
    MainWindows::MainWindows() noexcept : impl_(nullptr) {}

    MainWindows::~MainWindows() noexcept {
#ifdef _WIN32
        if (impl_) {
            impl_->finalizing = true;
        }
#endif
        destruct();
    }

    ErrorCode MainWindows::Impl::handle_command(Command& command) noexcept {
        switch (command.type) {
            case CommandType::NEED_DESTROY_RUNTIME:
                return handle_destroy_runtime();
            case CommandType::NEED_CLOSE_WINDOW:
                return handle_close_window();
            case CommandType::SET_VISIBILITY:
                return handle_set_visibility(command.visible, command.activate);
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
            case CommandType::QUERY_OBSERVATION_PAGE:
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
                if (!window || state != MainWindowsState::READY) {
                    return ErrorCode::WINDOW_CLOSING;
                }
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
            if (!command.observation_preparation) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            return prepare_observation(*command.observation_preparation);
        }
        if (command.type == CommandType::QUERY_OBSERVATION_PAGE) {
            if (!command.output_page) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            return observation.read_page(
                command.observation_cursor, command.observation_limit,
                *command.output_page, command.observation_through);
        }
        if (!command.output_changes) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        return observation.changes_since(command.observation_after,
                                         *command.output_changes);
    }

    void MainWindows::Impl::dispatch_command(Command& command) noexcept {
        command.finish(handle_command(command));
    }

    void MainWindows::Impl::Command::finish(ErrorCode status) noexcept {
        std::lock_guard<std::mutex> lock(mutex);
        result = status;
        complete = true;
        condition.notify_one();
    }

    ErrorCode MainWindows::set_title(const std::string& title) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        std::string value;
        try {
            value = title;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::Command command(Impl::CommandType::SET_TITLE);
        command.input_text = &value;
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::title(std::string& result) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::QUERY_TITLE);
        command.output_text = &result;
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::set_position(int x, int y) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::SET_POSITION);
        command.x = x;
        command.y = y;
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::position(int& x, int& y) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::QUERY_POSITION);
        const auto result = impl_->post_and_wait(command);
        if (result == ErrorCode::SUCCESS) {
            x = command.x;
            y = command.y;
        }
        return result;
    }

    ErrorCode MainWindows::set_size(unsigned int width,
                                    unsigned int height) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        if (width == 0 || height == 0 ||
            width >
                static_cast<unsigned int>((std::numeric_limits<int>::max)()) ||
            height >
                static_cast<unsigned int>((std::numeric_limits<int>::max)())) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        Impl::Command command(Impl::CommandType::SET_SIZE);
        command.width = width;
        command.height = height;
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::size(unsigned int& width,
                                unsigned int& height) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::QUERY_SIZE);
        const auto result = impl_->post_and_wait(command);
        if (result == ErrorCode::SUCCESS) {
            width = command.width;
            height = command.height;
        }
        return result;
    }

    ErrorCode MainWindows::show() noexcept {
        return impl_ ? impl_->set_visibility(true) : ErrorCode::NOT_CONSTRUCTED;
    }

    ErrorCode MainWindows::show_inactive() noexcept {
        return impl_ ? impl_->set_visibility(true, false)
                     : ErrorCode::NOT_CONSTRUCTED;
    }

    ErrorCode MainWindows::hide() noexcept {
        return impl_ ? impl_->set_visibility(false)
                     : ErrorCode::NOT_CONSTRUCTED;
    }

    ErrorCode MainWindows::Impl::set_visibility(bool visible,
                                                bool activate) noexcept {
        Command command(CommandType::SET_VISIBILITY);
        command.visible = visible;
        command.activate = activate;
        return post_and_wait(command);
    }

    ErrorCode MainWindows::is_visible(bool& visible) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::QUERY_VISIBILITY);
        const auto result = impl_->post_and_wait(command);
        if (result == ErrorCode::SUCCESS) {
            visible = command.visible;
        }
        return result;
    }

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
        if (is_on_ui_thread()) {
            return ErrorCode::SELF_JOIN;
        }
        std::unique_lock<std::mutex> lock(impl_->mutex);
        impl_->closed_condition.wait(lock, [this] {
            return impl_->window_closed || impl_->thread_exited;
        });
        return ErrorCode::SUCCESS;
    }

    ErrorCode MainWindows::destruct() noexcept {
        if (!impl_) {
            return ErrorCode::SUCCESS;
        }
        if (is_on_ui_thread()) {
            return ErrorCode::SELF_JOIN;
        }
        Impl::Command destroy(Impl::CommandType::NEED_DESTROY_RUNTIME);
        const auto result = impl_->post_and_wait(destroy);
        if (result != ErrorCode::SUCCESS) {
            if (destroy.complete) {
                std::lock_guard<std::mutex> lock(impl_->mutex);
                impl_->stopping = false;
            }
            return result;
        }
        const auto joined = join();
        if (joined == ErrorCode::SUCCESS) {
            delete impl_;
            impl_ = nullptr;
        }
        return joined;
    }
}  // namespace view_ferry
