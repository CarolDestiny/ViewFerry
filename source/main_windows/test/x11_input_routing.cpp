// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>
#include <view_ferry/button.hpp>
#include <view_ferry/context_menu.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/panel.hpp>

#include "x11_test_window.hpp"

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return false;                                                 \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using namespace view_ferry_test;
    constexpr auto OK = ErrorCode::SUCCESS;

    class ButtonProbe final : public Button {
    public:
        std::atomic<unsigned> clicks{0};

    private:
        void on_click(const ButtonClickEvent&) noexcept override { ++clicks; }
    };

    class Anchor final : public Control {
    public:
        std::vector<MenuItem> items;
        std::atomic<unsigned> opened{0};
        std::atomic<unsigned> returned{0};
        std::atomic<unsigned> stray_ups{0};
        std::atomic<ErrorCode> status{ErrorCode::INVALID_STATE};

    private:
        void on_mouse_down(const MouseEvent& event) noexcept override {
            if (event.button != MouseButton::LEFT) {
                return;
            }
            ++opened;
            std::string selected;
            status = ContextMenu::show(*this, event.position, items, selected);
            ++returned;
        }

        void on_mouse_up(const MouseEvent& event) noexcept override {
            if (event.button == MouseButton::LEFT) {
                ++stray_ups;
            }
        }
    };

    class Outer final : public Panel {
    public:
        std::atomic<unsigned> notices{0};

    private:
        void on_descendant_focus(Control&) noexcept override { ++notices; }
    };

    class Redirect final : public Panel {
    public:
        explicit Redirect(Control& destination) noexcept
            : destination_(destination) {}
        ErrorCode result = ErrorCode::INVALID_STATE;

    private:
        void on_descendant_focus(Control&) noexcept override {
            result = destination_.focus();
        }

        Control& destination_;
    };

    struct Key {
        xcb_keysym_t symbol;
        std::uint8_t type;
        xcb_timestamp_t time;
        std::uint16_t modifiers;
    };

    bool key_batch(NativeWindow& native, std::initializer_list<Key> batch) {
        auto* connection = native.connection();
        const auto root =
            xcb_setup_roots_iterator(xcb_get_setup(connection)).data->root;
        const std::unique_ptr<xcb_key_symbols_t,
                              decltype(&xcb_key_symbols_free)>
            keys(xcb_key_symbols_alloc(connection), &xcb_key_symbols_free);
        if (!keys) {
            return false;
        }
        std::vector<xcb_void_cookie_t> sends;
        for (const auto& key : batch) {
            const Reply<xcb_keycode_t> codes(
                xcb_key_symbols_get_keycode(keys.get(), key.symbol));
            if (!codes || !*codes) {
                return false;
            }
            xcb_key_press_event_t input = {};
            input.response_type = key.type;
            input.detail = *codes;
            input.event = native.id();
            input.root = root;
            input.same_screen = 1;
            input.time = key.time;
            input.state = key.modifiers;
            sends.push_back(xcb_send_event_checked(
                connection, 0, input.event,
                key.type == XCB_KEY_PRESS ? XCB_EVENT_MASK_KEY_PRESS
                                          : XCB_EVENT_MASK_KEY_RELEASE,
                reinterpret_cast<const char*>(&input)));
        }
        // X11 core repeat delivers both halves together. Queue the whole
        // batch before a checked round trip can expose one half.
        if (xcb_flush(connection) <= 0) {
            return false;
        }
        for (const auto cookie : sends) {
            if (const Reply<xcb_generic_error_t> error{
                    xcb_request_check(connection, cookie)}) {
                return false;
            }
        }
        return true;
    }

    bool show(MainWindows& window, NativeWindow& native, const char* title) {
        return window.show() == OK && native.ready() && wait_until([&] {
                   return native.find(title) && native.is_mapped(true);
               });
    }

    bool native_close(MainWindows& window, NativeWindow& native) {
        return native.request_close() && window.wait_closed() == OK &&
               window.destruct() == OK;
    }

    bool keys() {
        ButtonProbe button;
        MainWindows window;
        NativeWindow native;
        const char* title = "X11 key routing";
        VF_CHECK(button.set_size({110, 32}) == OK && window.construct() == OK &&
                 window.set_title(title) == OK && window.attach(button) == OK &&
                 show(window, native, title) && button.focus() == OK);
        VF_CHECK(key_batch(native, {{XK_space, XCB_KEY_PRESS, 100, 0},
                                    {XK_space, XCB_KEY_RELEASE, 200, 0},
                                    {XK_space, XCB_KEY_PRESS, 200, 0},
                                    {XK_space, XCB_KEY_RELEASE, 250, 0},
                                    {XK_space, XCB_KEY_PRESS, 250, 0},
                                    {XK_space, XCB_KEY_RELEASE, 300, 0}}));
        VF_CHECK(wait_until([&] { return button.clicks >= 1; }) &&
                 button.clicks == 1);
        VF_CHECK(key_batch(native,
                           {{XK_space, XCB_KEY_PRESS, 400, 0},
                            {XK_Alt_L, XCB_KEY_PRESS, 450, 0},
                            {XK_space, XCB_KEY_RELEASE, 500, XCB_MOD_MASK_1},
                            {XK_space, XCB_KEY_PRESS, 550, XCB_MOD_MASK_1},
                            {XK_Alt_L, XCB_KEY_RELEASE, 600, XCB_MOD_MASK_1},
                            {XK_space, XCB_KEY_RELEASE, 650, 0},
                            {XK_space, XCB_KEY_PRESS, XCB_CURRENT_TIME, 0},
                            {XK_space, XCB_KEY_RELEASE, XCB_CURRENT_TIME, 0},
                            {XK_space, XCB_KEY_PRESS, XCB_CURRENT_TIME, 0},
                            {XK_space, XCB_KEY_RELEASE, XCB_CURRENT_TIME, 0}}));
        VF_CHECK(native_close(window, native) && button.clicks == 3);
        return true;
    }

    bool popup_capture() {
        ButtonProbe button;
        Anchor anchor;
        MainWindows window;
        NativeWindow native;
        const char* title = "X11 popup input routing";
        MenuItem item;
        item.id = "command";
        item.text = "Command";
        anchor.items.push_back(item);
        VF_CHECK(anchor.set_position({10, 10}) == OK &&
                 anchor.set_size({100, 45}) == OK &&
                 button.set_position({160, 12}) == OK &&
                 button.set_size({110, 34}) == OK && window.construct() == OK &&
                 window.set_title(title) == OK && window.attach(anchor) == OK &&
                 window.attach(button) == OK && show(window, native, title));
        VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 24, 24) &&
                 wait_until([&] { return anchor.opened == 1; }) &&
                 native.pointer(XCB_BUTTON_RELEASE, 24, 24) &&
                 native.stroke(XK_Escape) &&
                 wait_until([&] { return anchor.returned == 1; }) &&
                 anchor.status == OK);
        VF_CHECK(native.click(180, 25) &&
                 wait_until([&] { return button.clicks == 1; }) &&
                 anchor.stray_ups == 0);
        VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 24, 24) &&
                 wait_until([&] { return anchor.opened == 2; }) &&
                 anchor.disable() == OK &&
                 wait_until([&] { return anchor.returned == 2; }) &&
                 anchor.status == OK);
        VF_CHECK(native.pointer(XCB_BUTTON_RELEASE, 24, 24) &&
                 native.click(180, 25) && native_close(window, native) &&
                 button.clicks == 2 && anchor.stray_ups == 0);
        return true;
    }

    bool visibility_and_focus() {
        ButtonProbe destination, original;
        Redirect inner(destination);
        Outer outer;
        MainWindows window;
        NativeWindow native;
        const char* title = "X11 visibility and reentrant focus";
        VF_CHECK(destination.set_position({150, 10}) == OK &&
                 destination.set_size({110, 34}) == OK &&
                 original.set_size({90, 32}) == OK &&
                 inner.set_size({120, 80}) == OK &&
                 outer.set_size({140, 120}) == OK &&
                 inner.add_child(original) == OK &&
                 outer.add_child(inner) == OK && window.construct() == OK &&
                 window.set_title(title) == OK && window.attach(outer) == OK &&
                 window.attach(destination) == OK &&
                 show(window, native, title));
        VF_CHECK(original.focus() == ErrorCode::INVALID_STATE &&
                 inner.result == OK);
        bool focused = false;
        VF_CHECK(destination.is_focused(focused) == OK && focused &&
                 outer.notices == 0);
        auto* connection = native.connection();
        const Reply<xcb_generic_error_t> unmap(xcb_request_check(
            connection, xcb_unmap_window_checked(connection, native.id())));
        VF_CHECK(!unmap && wait_until([&] {
            bool visible = true;
            return !native.is_mapped(true) &&
                   window.is_visible(visible) == OK && !visible;
        }));
        VF_CHECK(native.stroke(XK_space));
        const Reply<xcb_generic_error_t> map(xcb_request_check(
            connection, xcb_map_window_checked(connection, native.id())));
        VF_CHECK(!map && wait_until([&] {
            bool visible = false;
            return native.is_mapped(true) && window.is_visible(visible) == OK &&
                   visible && destination.is_focused(focused) == OK && !focused;
        }));
        VF_CHECK(destination.clicks == 0 && destination.focus() == OK &&
                 native.stroke(XK_space) && native_close(window, native) &&
                 destination.clicks == 1);
        return true;
    }
}  // namespace

int main() {
    return keys() && popup_capture() && visibility_and_focus() ? 0 : 1;
}
