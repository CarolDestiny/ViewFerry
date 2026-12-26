// SPDX-License-Identifier: Apache-2.0

#include <xcb/xcb.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr char USER_TIME[] = "_NET_WM_USER_TIME";

    template <class T>
    std::unique_ptr<T, decltype(&std::free)> own(T* reply) noexcept {
        return {reply, &std::free};
    }

    struct TestManager {
        TestManager() : connection(connect(), &xcb_disconnect) {
            auto screens =
                xcb_setup_roots_iterator(xcb_get_setup(connection.get()));
            for (int index = screen_index; index > 0 && screens.rem; --index) {
                xcb_screen_next(&screens);
            }
            VF_CHECK(screens.rem);
            const auto& screen = *screens.data;
            root = screen.root;
            const std::uint32_t redirect = XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT;
            check(xcb_change_window_attributes_checked(
                connection.get(), root, XCB_CW_EVENT_MASK, &redirect));

            const auto atom = own(xcb_intern_atom_reply(
                connection.get(),
                xcb_intern_atom(connection.get(), 0, sizeof(USER_TIME) - 1,
                                USER_TIME),
                nullptr));
            VF_CHECK(atom && atom->atom);
            time_atom = atom->atom;

            sentinel = xcb_generate_id(connection.get());
            check(xcb_create_window_checked(connection.get(), screen.root_depth,
                                            sentinel, root, 1, 1, 48, 36, 0,
                                            XCB_WINDOW_CLASS_INPUT_OUTPUT,
                                            screen.root_visual, 0, nullptr));
            map(sentinel);
            focus(sentinel);
        }

        xcb_connection_t* connect() noexcept {
            auto* value = xcb_connect(nullptr, &screen_index);
            VF_CHECK(value && !xcb_connection_has_error(value));
            return value;
        }

        void check(xcb_void_cookie_t cookie) const noexcept {
            const auto error = own(xcb_request_check(connection.get(), cookie));
            VF_CHECK(!error && !xcb_connection_has_error(connection.get()));
        }

        xcb_window_t input_focus() const noexcept {
            const auto reply = own(xcb_get_input_focus_reply(
                connection.get(), xcb_get_input_focus(connection.get()),
                nullptr));
            VF_CHECK(reply);
            return reply->focus;
        }

        xcb_window_t next_map() const noexcept {
            // The checked application request already reached Xvfb. A reply
            // on the manager's connection drains preceding events into XCB.
            (void)input_focus();
            while (auto* raw = xcb_poll_for_event(connection.get())) {
                const auto event = own(raw);
                if ((event->response_type & 0x7f) == XCB_MAP_REQUEST) {
                    const auto& map =
                        reinterpret_cast<const xcb_map_request_event_t&>(
                            *event);
                    VF_CHECK(map.parent == root && map.window != sentinel);
                    return map.window;
                }
            }
            VF_CHECK(false);
            return XCB_NONE;
        }

        void focus(xcb_window_t window) const noexcept {
            check(xcb_set_input_focus_checked(connection.get(),
                                              XCB_INPUT_FOCUS_NONE, window,
                                              XCB_CURRENT_TIME));
        }

        void map(xcb_window_t window) const noexcept {
            check(xcb_map_window_checked(connection.get(), window));
        }

        bool mapped(xcb_window_t window) const noexcept {
            const auto reply = own(xcb_get_window_attributes_reply(
                connection.get(),
                xcb_get_window_attributes(connection.get(), window), nullptr));
            VF_CHECK(reply);
            return reply->map_state == XCB_MAP_STATE_VIEWABLE;
        }

        void expect_time(xcb_window_t window,
                         const std::uint32_t* expected) const noexcept {
            const auto property = own(xcb_get_property_reply(
                connection.get(),
                xcb_get_property(connection.get(), 0, window, time_atom,
                                 XCB_GET_PROPERTY_TYPE_ANY, 0, 1),
                nullptr));
            VF_CHECK(property);
            if (!expected) {
                VF_CHECK(property->type == XCB_NONE);
                return;
            }
            VF_CHECK(property->type == XCB_ATOM_CARDINAL &&
                     property->format == 32 && property->value_len == 1 &&
                     property->bytes_after == 0);
            std::uint32_t value = 0;
            std::memcpy(&value, xcb_get_property_value(property.get()),
                        sizeof(value));
            VF_CHECK(value == *expected);
        }

        void set_time(xcb_window_t window, std::uint32_t timestamp) noexcept {
            check(xcb_change_property_checked(
                connection.get(), XCB_PROP_MODE_REPLACE, window, time_atom,
                XCB_ATOM_CARDINAL, 32, 1, &timestamp));
        }

        int screen_index = 0;
        std::unique_ptr<xcb_connection_t, decltype(&xcb_disconnect)> connection;
        xcb_window_t root = XCB_NONE;
        xcb_window_t sentinel = XCB_NONE;
        xcb_atom_t time_atom = XCB_NONE;
    };
}  // namespace

int main() {
    TestManager manager;
    MainWindows window;
    bool visible = true;
    VF_CHECK(window.show_inactive() == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.construct() == OK);
    VF_CHECK(window.is_visible(visible) == OK && !visible);

    VF_CHECK(window.show() == OK);
    const auto native = manager.next_map();
    manager.expect_time(native, nullptr);
    manager.map(native);
    VF_CHECK(window.hide() == OK);

    VF_CHECK(window.show_inactive() == OK && manager.next_map() == native);
    constexpr std::uint32_t NO_FOCUS = 0;
    manager.expect_time(native, &NO_FOCUS);
    VF_CHECK(!manager.mapped(native));
    VF_CHECK(manager.input_focus() == manager.sentinel);
    manager.map(native);
    VF_CHECK(manager.mapped(native));
    VF_CHECK(window.is_visible(visible) == OK && visible);
    VF_CHECK(manager.input_focus() == manager.sentinel);

    // The zero is a mapping hint. The manager may still focus this window.
    manager.focus(native);
    VF_CHECK(manager.input_focus() == native);
    VF_CHECK(window.hide() == OK);
    VF_CHECK(!manager.mapped(native));
    VF_CHECK(window.is_visible(visible) == OK && !visible);
    manager.focus(manager.sentinel);

    VF_CHECK(window.show() == OK && manager.next_map() == native);
    manager.expect_time(native, nullptr);
    manager.map(native);
    VF_CHECK(window.show_inactive() == OK);
    manager.expect_time(native, nullptr);
    VF_CHECK(manager.input_focus() == manager.sentinel);

    // Regular mapping preserves a nonzero activity timestamp.
    VF_CHECK(window.hide() == OK);
    constexpr std::uint32_t ACTIVITY = 7;
    manager.set_time(native, ACTIVITY);
    VF_CHECK(window.show() == OK && manager.next_map() == native);
    manager.expect_time(native, &ACTIVITY);
    manager.map(native);
    VF_CHECK(window.close() == OK && window.wait_closed() == OK);
    VF_CHECK(window.destruct() == OK);
    return 0;
}
