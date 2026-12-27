// SPDX-License-Identifier: Apache-2.0

#include <glib.h>
#include <poll.h>

#include <cerrno>
#include <chrono>
#include <cstring>
#include <memory>

#include "main_windows_impl.hpp"
#include "x11_requests.hpp"

namespace view_ferry {
    namespace {
        using main_windows_detail::atom;
        using main_windows_detail::checked;
        using main_windows_detail::reply;
        using Clock = std::chrono::steady_clock;
        constexpr auto OK = ErrorCode::SUCCESS;
        constexpr auto FAILED = ErrorCode::WINDOW_OPERATION_FAILED;
        constexpr std::size_t MAX_BYTES = 1024 * 1024;

        xcb_window_t selection_owner(xcb_connection_t* connection,
                                     xcb_atom_t selection) noexcept {
            const auto owner = reply(xcb_get_selection_owner_reply(
                connection, xcb_get_selection_owner(connection, selection),
                nullptr));
            return owner ? owner->owner : XCB_NONE;
        }

        bool valid_text(const char* data, std::size_t size) noexcept {
            return size <= MAX_BYTES &&
                   (!size ||
                    g_utf8_validate(data, static_cast<gssize>(size), nullptr));
        }

        ErrorCode read_property(xcb_connection_t* connection,
                                xcb_window_t window, xcb_atom_t property,
                                xcb_atom_t target,
                                std::string& result) noexcept {
            const auto data = reply(xcb_get_property_reply(
                connection,
                xcb_get_property(connection, 1, window, property, target, 0,
                                 MAX_BYTES / 4),
                nullptr));
            if (!data || data->type != target || data->format != 8 ||
                data->bytes_after || data->value_len > MAX_BYTES) {
                return FAILED;
            }
            const auto* bytes =
                static_cast<const char*>(xcb_get_property_value(data.get()));
            const auto size = data->value_len;
            try {
                std::string text;
                if (target == XCB_ATOM_STRING) {
                    // The legacy STRING target represents ISO-8859-1.
                    text.reserve(size);
                    for (std::size_t i = 0; i < size; ++i) {
                        const auto value = static_cast<unsigned char>(bytes[i]);
                        if (!value) {
                            return FAILED;
                        }
                        if (value < 128) {
                            text.push_back(static_cast<char>(value));
                        } else {
                            text.push_back(
                                static_cast<char>(0xc0 | (value >> 6)));
                            text.push_back(
                                static_cast<char>(0x80 | (value & 63)));
                        }
                        if (text.size() > MAX_BYTES) {
                            return FAILED;
                        }
                    }
                } else {
                    if (!valid_text(bytes, size)) {
                        return FAILED;
                    }
                    text.assign(bytes, size);
                }
                result.swap(text);
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            return OK;
        }

        ErrorCode request_text(xcb_connection_t* connection,
                               xcb_window_t requestor, xcb_atom_t selection,
                               xcb_atom_t target, xcb_atom_t property,
                               const Clock::time_point& deadline,
                               std::string& result) noexcept {
            if (!checked(connection, xcb_convert_selection_checked(
                                         connection, requestor, selection,
                                         target, property, XCB_CURRENT_TIME))) {
                return FAILED;
            }
            for (;;) {
                const auto remaining =
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        deadline - Clock::now());
                if (remaining.count() <= 0) {
                    return FAILED;
                }
                auto event = reply(xcb_poll_for_event(connection));
                if (event) {
                    if ((event->response_type & 0x7f) != XCB_SELECTION_NOTIFY) {
                        continue;
                    }
                    const auto& notice =
                        reinterpret_cast<const xcb_selection_notify_event_t&>(
                            *event);
                    if (notice.requestor != requestor ||
                        notice.selection != selection ||
                        notice.target != target) {
                        continue;
                    }
                    if (notice.property == XCB_NONE) {
                        return ErrorCode::INVALID_STATE;
                    }
                    return notice.property == property
                               ? read_property(connection, requestor, property,
                                               target, result)
                               : FAILED;
                }
                if (xcb_connection_has_error(connection)) {
                    return FAILED;
                }
                pollfd socket{xcb_get_file_descriptor(connection), POLLIN, 0};
                const auto count =
                    ::poll(&socket, 1, static_cast<int>(remaining.count()));
                if (count == 0 || (count < 0 && errno != EINTR)) {
                    return FAILED;
                }
            }
        }
    }  // namespace

    bool MainWindows::Impl::prepare_clipboard() noexcept {
        if (!window || !connection || !local_thread()) {
            return false;
        }
        if (!clipboard) {
            clipboard = atom(connection, "CLIPBOARD");
        }
        if (!clipboard_targets) {
            clipboard_targets = atom(connection, "TARGETS");
        }
        if (!clipboard_mime) {
            clipboard_mime = atom(connection, "text/plain;charset=utf-8");
        }
        return clipboard && clipboard_targets && clipboard_mime;
    }

    ErrorCode MainWindows::Impl::set_clipboard(
        const std::string& text) noexcept {
        if (!prepare_clipboard()) {
            return FAILED;
        }
        if (!valid_text(text.data(), text.size())) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        // A direct property transfer must fit in one server request.
        const auto words = xcb_get_maximum_request_length(connection);
        if (words <= 8 || text.size() > 4ULL * (words - 8)) {
            return FAILED;
        }
        std::string value;
        try {
            value = text;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (!checked(connection,
                     xcb_set_selection_owner_checked(
                         connection, window, clipboard, XCB_CURRENT_TIME)) ||
            selection_owner(connection, clipboard) != window) {
            return FAILED;
        }
        clipboard_text.swap(value);
        return OK;
    }

    ErrorCode MainWindows::Impl::get_clipboard(std::string& result) noexcept {
        if (!prepare_clipboard()) {
            return FAILED;
        }
        const auto owner = selection_owner(connection, clipboard);
        if (!owner) {
            return FAILED;
        }
        if (owner == window) {
            try {
                result = clipboard_text;
                return OK;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        // A short-lived requestor keeps selection notifications separate from
        // input in the main connection. No nested editing callbacks run here.
        int index = 0;
        const std::unique_ptr<xcb_connection_t, decltype(&xcb_disconnect)>
            client(xcb_connect(display_name.c_str(), &index), &xcb_disconnect);
        auto* conn = client.get();
        if (!conn || xcb_connection_has_error(conn)) {
            return FAILED;
        }
        auto screens = xcb_setup_roots_iterator(xcb_get_setup(conn));
        for (int i = 0; screens.rem && i < index; ++i) {
            xcb_screen_next(&screens);
        }
        if (!screens.rem || selection_owner(conn, clipboard) != owner) {
            return FAILED;
        }
        const auto requestor = xcb_generate_id(conn);
        if (!checked(conn, xcb_create_window_checked(
                               conn, XCB_COPY_FROM_PARENT, requestor,
                               screens.data->root, 0, 0, 1, 1, 0,
                               XCB_WINDOW_CLASS_INPUT_ONLY,
                               XCB_COPY_FROM_PARENT, 0, nullptr))) {
            return FAILED;
        }
        const auto deadline = Clock::now() + std::chrono::milliseconds(350);
        const xcb_atom_t targets[] = {utf8, clipboard_mime, XCB_ATOM_STRING};
        for (auto format : targets) {
            std::string value;
            const auto status = request_text(conn, requestor, clipboard, format,
                                             clipboard, deadline, value);
            if (status == ErrorCode::INVALID_STATE) {
                continue;
            }
            if (status != OK) {
                return status;
            }
            if (selection_owner(conn, clipboard) != owner) {
                return FAILED;
            }
            result.swap(value);
            return OK;
        }
        return FAILED;
    }

    bool MainWindows::Impl::clipboard_event(
        const xcb_generic_event_t& event) noexcept {
        if (!clipboard) {
            return false;
        }
        if (event.response_type == XCB_SELECTION_CLEAR) {
            const auto& clear =
                reinterpret_cast<const xcb_selection_clear_event_t&>(event);
            if (clear.owner == window && clear.selection == clipboard &&
                selection_owner(connection, clipboard) != window) {
                clipboard_text.clear();
            }
            return true;
        }
        if (event.response_type != XCB_SELECTION_REQUEST) {
            return false;
        }
        const auto& request =
            reinterpret_cast<const xcb_selection_request_event_t&>(event);
        if (request.owner != window || request.selection != clipboard) {
            return true;
        }

        const auto property =
            request.property ? request.property : request.target;
        bool written = false;
        if (selection_owner(connection, clipboard) == window) {
            if (request.target == clipboard_targets) {
                const xcb_atom_t formats[] = {clipboard_targets, utf8,
                                              clipboard_mime};
                written =
                    checked(connection, xcb_change_property_checked(
                                            connection, XCB_PROP_MODE_REPLACE,
                                            request.requestor, property,
                                            XCB_ATOM_ATOM, 32, 3, formats));
            } else if (request.target == utf8 ||
                       request.target == clipboard_mime) {
                written = checked(
                    connection,
                    xcb_change_property_checked(
                        connection, XCB_PROP_MODE_REPLACE, request.requestor,
                        property, request.target, 8,
                        static_cast<std::uint32_t>(clipboard_text.size()),
                        clipboard_text.data()));
            }
        }
        xcb_selection_notify_event_t notice{};
        notice.response_type = XCB_SELECTION_NOTIFY;
        notice.time = request.time;
        notice.requestor = request.requestor;
        notice.selection = request.selection;
        notice.target = request.target;
        notice.property = written ? property : XCB_NONE;
        char wire[32] = {};
        static_assert(sizeof(notice) <= sizeof(wire), "X11 event size");
        std::memcpy(wire, &notice, sizeof(notice));
        xcb_send_event(connection, 0, request.requestor,
                       XCB_EVENT_MASK_NO_EVENT, wire);
        xcb_flush(connection);
        return true;
    }
}  // namespace view_ferry
