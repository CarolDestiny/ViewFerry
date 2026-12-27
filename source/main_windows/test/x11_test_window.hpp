// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_X11_TEST_WINDOW_HPP_
#define VIEW_FERRY_X11_TEST_WINDOW_HPP_

#include <X11/keysym.h>
#include <xcb/xcb.h>
#include <xcb/xcb_keysyms.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <vector>

// Use a second XCB client on the private test display. Target an identified
// window directly, without moving the server pointer or changing input focus.
namespace view_ferry_test {
    struct FreeReply {
        void operator()(void* value) const noexcept { std::free(value); }
    };

    template <typename T>
    using Reply = std::unique_ptr<T, FreeReply>;

    template <typename Predicate>
    bool wait_until(Predicate ready) {
        const auto deadline =
            std::chrono::steady_clock::now() + std::chrono::seconds(3);
        do {
            if (ready()) {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        } while (std::chrono::steady_clock::now() < deadline);
        return false;
    }

    class NativeWindow {
    public:
        NativeWindow()
            : connection_(xcb_connect(nullptr, &screen_number_),
                          &xcb_disconnect),
              keys_(nullptr, &xcb_key_symbols_free) {
            if (!connection_ || xcb_connection_has_error(connection_.get())) {
                return;
            }
            const auto* setup = xcb_get_setup(connection_.get());
            auto screens = xcb_setup_roots_iterator(setup);
            for (int i = 0; screens.rem && i < screen_number_; ++i) {
                xcb_screen_next(&screens);
            }
            if (screens.rem) {
                root_ = screens.data->root;
                image_order_ = setup->image_byte_order;
                keys_.reset(xcb_key_symbols_alloc(connection_.get()));
            }
        }

        xcb_connection_t* connection() const noexcept {
            return connection_.get();
        }
        xcb_window_t id() const noexcept { return window_; }

        bool ready() const noexcept { return root_ != XCB_NONE && keys_; }

        bool find(const std::string& title) {
            auto* conn = connection_.get();
            const Reply<xcb_query_tree_reply_t> tree(xcb_query_tree_reply(
                conn, xcb_query_tree(conn, root_), nullptr));
            if (!tree) {
                return false;
            }
            const auto children = xcb_query_tree_children(tree.get());
            const auto count = xcb_query_tree_children_length(tree.get());
            for (int i = 0; i < count; ++i) {
                if (has_title(children[i], title)) {
                    window_ = children[i];
                    return true;
                }
            }
            return false;
        }

        bool has_title(const std::string& title) const {
            return has_title(window_, title);
        }

        bool is_mapped(bool expected) const {
            auto* conn = connection_.get();
            const Reply<xcb_get_window_attributes_reply_t> attributes(
                xcb_get_window_attributes_reply(
                    conn, xcb_get_window_attributes(conn, window_), nullptr));
            return attributes && (attributes->map_state ==
                                  XCB_MAP_STATE_VIEWABLE) == expected;
        }

        bool exists() const {
            auto* conn = connection_.get();
            const Reply<xcb_get_window_attributes_reply_t> attributes(
                xcb_get_window_attributes_reply(
                    conn, xcb_get_window_attributes(conn, window_), nullptr));
            return attributes != nullptr;
        }

        bool resize(std::uint32_t width, std::uint32_t height) const {
            const std::uint32_t values[] = {width, height};
            return checked(xcb_configure_window_checked(
                connection_.get(), window_,
                XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, values));
        }

        bool pointer(std::uint8_t type, std::int16_t x, std::int16_t y,
                     std::uint8_t button = XCB_BUTTON_INDEX_1) const {
            xcb_button_press_event_t event = {};
            event.response_type = type;
            event.detail = button;
            event.root = root_;
            event.event = window_;
            event.root_x = x;
            event.root_y = y;
            event.event_x = x;
            event.event_y = y;
            event.same_screen = 1;
            switch (type) {
                case XCB_BUTTON_PRESS:
                    return send(XCB_EVENT_MASK_BUTTON_PRESS, event);
                case XCB_BUTTON_RELEASE:
                    if (button >= 1 && button <= 5) {
                        event.state = XCB_BUTTON_MASK_1 << (button - 1);
                    }
                    return send(XCB_EVENT_MASK_BUTTON_RELEASE, event);
                case XCB_LEAVE_NOTIFY:
                    return send(XCB_EVENT_MASK_LEAVE_WINDOW, event);
                case XCB_MOTION_NOTIFY:
                    // Button and motion events use the same wire coordinates.
                    event.detail = XCB_MOTION_NORMAL;
                    event.state = XCB_BUTTON_MASK_1;
                    return send(XCB_EVENT_MASK_POINTER_MOTION |
                                    XCB_EVENT_MASK_BUTTON_1_MOTION,
                                event);
            }
            return false;
        }

        bool click(std::int16_t x, std::int16_t y,
                   std::uint8_t button = XCB_BUTTON_INDEX_1) const {
            return pointer(XCB_BUTTON_PRESS, x, y, button) &&
                   pointer(XCB_BUTTON_RELEASE, x, y, button);
        }

        bool wheel(std::int16_t x, std::int16_t y, int delta) const {
            if (!delta) {
                return false;
            }
            return click(x, y,
                         delta > 0 ? XCB_BUTTON_INDEX_4 : XCB_BUTTON_INDEX_5);
        }

        bool key(std::uint8_t type, xcb_keysym_t symbol,
                 std::uint16_t modifiers = 0) const {
            if (type != XCB_KEY_PRESS && type != XCB_KEY_RELEASE) {
                return false;
            }
            const Reply<xcb_keycode_t> codes(
                xcb_key_symbols_get_keycode(keys_.get(), symbol));
            if (!codes || codes.get()[0] == XCB_NO_SYMBOL) {
                return false;
            }
            xcb_key_press_event_t event = {};
            event.detail = codes.get()[0];
            event.root = root_;
            event.event = window_;
            event.same_screen = 1;
            event.response_type = type;
            event.state = modifiers;
            return send(type == XCB_KEY_PRESS ? XCB_EVENT_MASK_KEY_PRESS
                                              : XCB_EVENT_MASK_KEY_RELEASE,
                        event);
        }

        bool stroke(xcb_keysym_t symbol, std::uint16_t modifiers = 0) const {
            return key(XCB_KEY_PRESS, symbol, modifiers) &&
                   key(XCB_KEY_RELEASE, symbol, modifiers);
        }

        bool request_close() const {
            const auto protocols = atom("WM_PROTOCOLS");
            const auto delete_window = atom("WM_DELETE_WINDOW");
            if (protocols == XCB_ATOM_NONE || delete_window == XCB_ATOM_NONE) {
                return false;
            }
            const auto property =
                get_property(window_, protocols, XCB_ATOM_ATOM);
            if (!property || property->format != 32) {
                return false;
            }
            const auto* supported = static_cast<const xcb_atom_t*>(
                xcb_get_property_value(property.get()));
            const auto* end = supported + property->value_len;
            if (std::find(supported, end, delete_window) == end) {
                return false;
            }
            xcb_client_message_event_t event = {};
            event.response_type = XCB_CLIENT_MESSAGE;
            event.format = 32;
            event.window = window_;
            event.type = protocols;
            event.data.data32[0] = delete_window;
            event.data.data32[1] = XCB_CURRENT_TIME;
            return send(XCB_EVENT_MASK_NO_EVENT, event);
        }

        std::vector<std::uint8_t> pixels(std::int16_t x, std::int16_t y,
                                         std::uint16_t width,
                                         std::uint16_t height) const {
            auto* conn = connection_.get();
            const Reply<xcb_get_image_reply_t> image(xcb_get_image_reply(
                conn,
                xcb_get_image(conn, XCB_IMAGE_FORMAT_Z_PIXMAP, window_, x, y,
                              width, height, 0xffffffffu),
                nullptr));
            if (!image) {
                return {};
            }
            const auto* data = xcb_get_image_data(image.get());
            return {data, data + xcb_get_image_data_length(image.get())};
        }

        bool has_color(std::int16_t x, std::int16_t y,
                       std::uint32_t expected) const {
            // This test uses Xvfb's default TrueColor display at depth 24.
            const auto data = pixels(x, y, 1, 1);
            if (data.size() != 4) {
                return false;
            }
            std::uint32_t native = 0;
            for (std::size_t i = 0; i < data.size(); ++i) {
                const auto byte = image_order_ == XCB_IMAGE_ORDER_LSB_FIRST
                                      ? data[i]
                                      : data[data.size() - i - 1];
                native |= static_cast<std::uint32_t>(byte) << (8 * i);
            }
            return (native & 0x00ffffffu) == expected;
        }

    private:
        bool checked(xcb_void_cookie_t cookie) const {
            return !Reply<xcb_generic_error_t>(
                xcb_request_check(connection_.get(), cookie));
        }

        template <typename Event>
        bool send(std::uint32_t mask, const Event& event) const {
            char wire[32] = {};
            const auto* bytes = reinterpret_cast<const char*>(&event);
            static_assert(sizeof(Event) <= sizeof(wire), "X11 event size");
            std::copy_n(bytes, sizeof(Event), wire);
            return checked(xcb_send_event_checked(connection_.get(), 0, window_,
                                                  mask, wire));
        }

        xcb_atom_t atom(const std::string& name) const {
            auto* conn = connection_.get();
            const Reply<xcb_intern_atom_reply_t> reply(xcb_intern_atom_reply(
                conn, xcb_intern_atom(conn, 1, name.size(), name.c_str()),
                nullptr));
            return reply ? reply->atom : static_cast<xcb_atom_t>(XCB_ATOM_NONE);
        }

        Reply<xcb_get_property_reply_t> get_property(xcb_window_t window,
                                                     xcb_atom_t name,
                                                     xcb_atom_t type) const {
            auto* conn = connection_.get();
            return Reply<xcb_get_property_reply_t>(xcb_get_property_reply(
                conn, xcb_get_property(conn, 0, window, name, type, 0, 128),
                nullptr));
        }

        bool has_title(xcb_window_t window, const std::string& title) const {
            const auto property = get_property(window, XCB_ATOM_WM_NAME,
                                               XCB_GET_PROPERTY_TYPE_ANY);
            return property && property->format == 8 &&
                   property->value_len == title.size() &&
                   std::equal(title.begin(), title.end(),
                              static_cast<const char*>(
                                  xcb_get_property_value(property.get())));
        }

        int screen_number_ = 0;
        std::unique_ptr<xcb_connection_t, decltype(&xcb_disconnect)>
            connection_;
        std::unique_ptr<xcb_key_symbols_t, decltype(&xcb_key_symbols_free)>
            keys_;
        xcb_window_t root_ = XCB_NONE;
        xcb_window_t window_ = XCB_NONE;
        std::uint8_t image_order_ = XCB_IMAGE_ORDER_LSB_FIRST;
    };
}  // namespace view_ferry_test

#endif  // VIEW_FERRY_X11_TEST_WINDOW_HPP_
