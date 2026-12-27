// SPDX-License-Identifier: Apache-2.0

#include <glib.h>

#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "main_windows_impl.hpp"
#include "x11_requests.hpp"

namespace view_ferry {
    namespace {
        constexpr auto OK = ErrorCode::SUCCESS;
        constexpr auto FAILED = ErrorCode::WINDOW_OPERATION_FAILED;

        using main_windows_detail::atom;
        using main_windows_detail::checked;
        using main_windows_detail::reply;

        bool prepare_mapping(xcb_connection_t* connection, xcb_window_t window,
                             bool activate, xcb_atom_t& hint) noexcept {
            if (!activate) {
                if (!hint) {
                    hint = atom(connection, "_NET_WM_USER_TIME");
                    if (!hint) {
                        return false;
                    }
                }
                // EWMH reserves zero for a window that requests no initial
                // focus. Send the hint before the window manager sees a map.
                const std::uint32_t time = 0;
                return checked(connection,
                               xcb_change_property_checked(
                                   connection, XCB_PROP_MODE_REPLACE, window,
                                   hint, XCB_ATOM_CARDINAL, 32, 1, &time));
            }
            if (!hint) {
                return true;
            }

            const auto property = reply(xcb_get_property_reply(
                connection,
                xcb_get_property(connection, 0, window, hint, XCB_ATOM_CARDINAL,
                                 0, 1),
                nullptr));
            if (!property) {
                return false;
            }
            if (property->type != XCB_ATOM_CARDINAL || property->format != 32 ||
                property->value_len != 1 || property->bytes_after != 0) {
                return true;
            }
            std::uint32_t time = 0;
            std::memcpy(&time, xcb_get_property_value(property.get()),
                        sizeof(time));
            // Ordinary mapping uses the usual window-manager policy. Remove
            // the no-focus hint without changing an existing activity time.
            return time != 0 ||
                   checked(connection, xcb_delete_property_checked(
                                           connection, window, hint));
        }

        xcb_visualtype_t* root_visual(xcb_screen_t& screen) noexcept {
            for (auto depth = xcb_screen_allowed_depths_iterator(&screen);
                 depth.rem; xcb_depth_next(&depth)) {
                for (auto visual = xcb_depth_visuals_iterator(depth.data);
                     visual.rem; xcb_visualtype_next(&visual)) {
                    if (visual.data->visual_id == screen.root_visual) {
                        return visual.data;
                    }
                }
            }
            return nullptr;
        }
    }  // namespace

    ErrorCode MainWindows::Impl::handle_create_window() noexcept {
        constexpr auto failure = ErrorCode::WINDOW_CREATION_FAILED;
        int index = 0;
        const auto* display = std::getenv("DISPLAY");
        if (!display || !*display) {
            return failure;
        }
        try {
            display_name = display;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        connection = xcb_connect(display_name.c_str(), &index);
        if (!connection || xcb_connection_has_error(connection)) {
            return failure;
        }
        auto screens = xcb_setup_roots_iterator(xcb_get_setup(connection));
        while (index-- > 0 && screens.rem) {
            xcb_screen_next(&screens);
        }
        if (!screens.rem) {
            return failure;
        }
        auto& screen = *screens.data;
        auto* visual = root_visual(screen);
        keys = xcb_key_symbols_alloc(connection);
        protocols = atom(connection, "WM_PROTOCOLS");
        delete_window = atom(connection, "WM_DELETE_WINDOW");
        net_name = atom(connection, "_NET_WM_NAME");
        utf8 = atom(connection, "UTF8_STRING");
        if (!visual || !keys || !protocols || !delete_window || !net_name ||
            !utf8) {
            return failure;
        }
        const std::uint32_t values[] = {
            screen.white_pixel,
            XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_STRUCTURE_NOTIFY |
                XCB_EVENT_MASK_FOCUS_CHANGE | XCB_EVENT_MASK_BUTTON_PRESS |
                XCB_EVENT_MASK_BUTTON_RELEASE | XCB_EVENT_MASK_POINTER_MOTION |
                XCB_EVENT_MASK_LEAVE_WINDOW | XCB_EVENT_MASK_KEY_PRESS |
                XCB_EVENT_MASK_KEY_RELEASE};
        window = xcb_generate_id(connection);
        if (!checked(connection,
                     xcb_create_window_checked(
                         connection, screen.root_depth, window, screen.root, 0,
                         0, width, height, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT,
                         screen.root_visual,
                         XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK, values)) ||
            !checked(connection,
                     xcb_change_property_checked(
                         connection, XCB_PROP_MODE_REPLACE, window, protocols,
                         XCB_ATOM_ATOM, 32, 1, &delete_window))) {
            return failure;
        }
        try {
            if (write_title("ViewFerry") != OK) {
                return failure;
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        surface =
            cairo_xcb_surface_create(connection, window, visual, width, height);
        if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
            return failure;
        }
        state = MainWindowsState::READY;
        return OK;
    }

    void MainWindows::Impl::release_native() noexcept {
        next_event.reset();
        if (surface) {
            // This connection belongs to one window. Finish Cairo's cached
            // device before XCB can recycle the connection address on reopen.
            cairo_surface_finish(surface);
            if (auto* device = cairo_surface_get_device(surface)) {
                cairo_device_finish(device);
            }
            cairo_surface_destroy(surface);
            surface = nullptr;
        }
        if (keys) {
            xcb_key_symbols_free(keys);
            keys = nullptr;
        }
        if (connection) {
            if (window && !xcb_connection_has_error(connection)) {
                checked(connection,
                        xcb_destroy_window_checked(connection, window));
            }
            xcb_disconnect(connection);
            connection = nullptr;
        }
        inactive_time_hint = XCB_NONE;
        clipboard_text.clear();
    }

    ErrorCode MainWindows::Impl::handle_close_window() noexcept {
        if (state == MainWindowsState::CLOSING || !window) {
            return ErrorCode::WINDOW_CLOSING;
        }
        if (active || state != MainWindowsState::READY) {
            return ErrorCode::INVALID_STATE;
        }
        on_window_destroyed();
        return OK;
    }

    void MainWindows::Impl::on_window_destroyed() noexcept {
        state = MainWindowsState::CLOSING;
        visible = false;
        reset_input();
        // Children were registered after their parents. Unbind them before
        // releasing the drawable, including when the X server went away.
        while (!observation_bindings.empty()) {
            auto& binding = observation_bindings.back();
            binding.control->detach(*this, binding.control->generation);
            ObservationChange change;
            observation.detach(binding.identity, change);
            observation_bindings.pop_back();
        }
        release_native();
        window = XCB_NONE;
        {
            std::lock_guard<std::mutex> lock(mutex);
            window_closed = true;
        }
        closed_condition.notify_all();
    }

    ErrorCode MainWindows::Impl::handle_destroy_runtime() noexcept {
        if (active) {
            return ErrorCode::INVALID_STATE;
        }
        if (window) {
            on_window_destroyed();
        }
        state = MainWindowsState::DESTRUCTING;
        return OK;
    }

    ErrorCode MainWindows::Impl::handle_set_visibility(bool show,
                                                       bool activate) noexcept {
        if (!dispatch_ready()) {
            return ErrorCode::WINDOW_CLOSING;
        }
        if (show && !visible && (!activate || inactive_time_hint) &&
            !prepare_mapping(connection, window, activate,
                             inactive_time_hint)) {
            return FAILED;
        }
        const auto request = show
                                 ? xcb_map_window_checked(connection, window)
                                 : xcb_unmap_window_checked(connection, window);
        if (!checked(connection, request)) {
            return FAILED;
        }
        visibility_sequence = request.sequence;
        apply_visibility(show);
        if (show) {
            repaint();
        }
        return OK;
    }

    ErrorCode MainWindows::Impl::handle_query_visibility(
        bool& result) const noexcept {
        if (!dispatch_ready()) {
            return ErrorCode::WINDOW_CLOSING;
        }
        return native_visibility(result);
    }

    ErrorCode MainWindows::Impl::native_visibility(
        bool& mapped) const noexcept {
        const auto attributes = reply(xcb_get_window_attributes_reply(
            connection, xcb_get_window_attributes(connection, window),
            nullptr));
        if (!attributes) {
            return FAILED;
        }
        mapped = attributes->map_state == XCB_MAP_STATE_VIEWABLE;
        return OK;
    }

    void MainWindows::Impl::apply_visibility(bool mapped) noexcept {
        if (visible == mapped) {
            return;
        }
        visible = mapped;
        if (visible) {
            repaint();
        } else {
            reset_input();
        }
    }

    ErrorCode MainWindows::Impl::write_title(
        const std::string& title) noexcept {
        if (title.size() > INT_MAX ||
            !g_utf8_validate(title.c_str(), title.size(), nullptr)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        // Limit both property writes to a single X request each.
        if (title.size() + 32 >
            4ULL * xcb_get_maximum_request_length(connection)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const auto property = [&](xcb_atom_t key, xcb_atom_t type) {
            return checked(connection,
                           xcb_change_property_checked(
                               connection, XCB_PROP_MODE_REPLACE, window, key,
                               type, 8, title.size(), title.data()));
        };
        return property(XCB_ATOM_WM_NAME, XCB_ATOM_STRING) &&
                       property(net_name, utf8)
                   ? OK
                   : FAILED;
    }

    ErrorCode MainWindows::Impl::handle_title(Command& command) noexcept {
        if (!dispatch_ready()) {
            return ErrorCode::WINDOW_CLOSING;
        }
        if (command.type == CommandType::SET_TITLE) {
            return write_title(*command.input_text);
        }
        auto property = reply(xcb_get_property_reply(
            connection,
            xcb_get_property(connection, 0, window, net_name, utf8, 0,
                             xcb_get_maximum_request_length(connection)),
            nullptr));
        if (!property || property->type != utf8 || property->format != 8 ||
            property->bytes_after) {
            return FAILED;
        }
        try {
            command.output_text->assign(
                static_cast<const char*>(
                    xcb_get_property_value(property.get())),
                xcb_get_property_value_length(property.get()));
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return OK;
    }

    void MainWindows::Impl::resize(int w, int h) noexcept {
        if (w == width && h == height) {
            return;
        }
        width = w;
        height = h;
        cairo_xcb_surface_set_size(surface, width, height);
        layout_error = OK;
        reflow_children(nullptr);
        repaint();
    }

    ErrorCode MainWindows::Impl::handle_geometry(Command& command) noexcept {
        if (!dispatch_ready()) {
            return ErrorCode::WINDOW_CLOSING;
        }
        if (command.type == CommandType::QUERY_POSITION) {
            auto geometry = reply(xcb_get_geometry_reply(
                connection, xcb_get_geometry(connection, window), nullptr));
            if (!geometry) {
                return FAILED;
            }
            auto position = reply(xcb_translate_coordinates_reply(
                connection,
                xcb_translate_coordinates(connection, window, geometry->root, 0,
                                          0),
                nullptr));
            if (!position) {
                return FAILED;
            }
            command.x = position->dst_x;
            command.y = position->dst_y;
            return OK;
        }
        if (command.type == CommandType::SET_POSITION) {
            if (command.x < INT16_MIN || command.x > INT16_MAX ||
                command.y < INT16_MIN || command.y > INT16_MAX) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            const std::uint32_t values[] = {
                static_cast<std::uint32_t>(command.x),
                static_cast<std::uint32_t>(command.y)};
            return checked(
                       connection,
                       xcb_configure_window_checked(
                           connection, window,
                           XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y, values))
                       ? OK
                       : FAILED;
        }
        if (command.type == CommandType::SET_SIZE) {
            if (command.width > INT16_MAX || command.height > INT16_MAX) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            const std::uint32_t values[] = {command.width, command.height};
            if (!checked(connection,
                         xcb_configure_window_checked(
                             connection, window,
                             XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT,
                             values))) {
                return FAILED;
            }
            resize(command.width, command.height);
        } else {
            command.width = width;
            command.height = height;
        }
        return OK;
    }

    bool MainWindows::Impl::dispatch_ready() const noexcept {
        return window && state == MainWindowsState::READY;
    }

    bool MainWindows::Impl::native_enabled(const Backend&) const noexcept {
        // All controls share the top-level X drawable. The common walk checks
        // visibility and enabled state on each logical ancestor.
        return dispatch_ready();
    }

    ErrorCode MainWindows::Impl::bind_control(Command& command) noexcept {
        return command.control->attach(*this, command.parent);
    }

    ErrorCode MainWindows::Impl::parent_bounds(
        const ObservationBinding& binding, LayoutRect& bounds) const noexcept {
        if (!binding.control || !window) {
            return ErrorCode::INVALID_STATE;
        }
        const auto* parent = binding.control->parent;
        bounds = {0, 0, parent ? parent->size.width : width,
                  parent ? parent->size.height : height};
        return OK;
    }

    void MainWindows::Impl::request_layout() noexcept {
        layout_pending = dispatch_ready();
    }

    void MainWindows::Impl::invalidate_window() noexcept { repaint(); }

    void MainWindows::Impl::repaint() noexcept { dirty = true; }
}  // namespace view_ferry
