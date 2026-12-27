// SPDX-License-Identifier: Apache-2.0

#include <X11/keysym.h>
#include <unistd.h>
#include <xcb/xcb.h>
#include <xcb/xcb_keysyms.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include <view_ferry/button.hpp>
#include <view_ferry/check_box.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/progress_bar.hpp>

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return false;                                                 \
        }                                                                 \
    } while (false)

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

        bool pointer(std::uint8_t type, std::int16_t x, std::int16_t y) const {
            xcb_button_press_event_t event = {};
            event.response_type = type;
            event.detail = XCB_BUTTON_INDEX_1;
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
                    event.state = XCB_BUTTON_MASK_1;
                    return send(XCB_EVENT_MASK_BUTTON_RELEASE, event);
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

        bool click(std::int16_t x, std::int16_t y) const {
            return pointer(XCB_BUTTON_PRESS, x, y) &&
                   pointer(XCB_BUTTON_RELEASE, x, y);
        }

        bool stroke(xcb_keysym_t symbol) const {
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
            event.response_type = XCB_KEY_PRESS;
            if (!send(XCB_EVENT_MASK_KEY_PRESS, event)) {
                return false;
            }
            event.response_type = XCB_KEY_RELEASE;
            return send(XCB_EVENT_MASK_KEY_RELEASE, event);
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

    struct Option final : CheckBox {
        std::atomic<unsigned> cancellations{0};
        void on_cancel() noexcept override { ++cancellations; }
    };

    class StatusButton final : public Button {
    public:
        explicit StatusButton(Label& label) : label_(label) {}

        std::atomic<unsigned> cancellations{0};
        void on_cancel() noexcept override { ++cancellations; }
        std::atomic<unsigned> clicks{0};
        std::atomic<ButtonClickSource> source{ButtonClickSource::MOUSE};
        std::atomic<ErrorCode> label_result{ErrorCode::INVALID_STATE};
        std::atomic<bool> ran_on_ui_thread{false};

        const std::string mouse_text = "Mouse action received";
        const std::string key_text = "Keyboard action received";

    private:
        void on_click(const ButtonClickEvent& event) noexcept override {
            ran_on_ui_thread = std::this_thread::get_id() != caller_;
            source = event.source;
            label_result = label_.set_text(
                event.source == ButtonClickSource::MOUSE ? mouse_text
                                                         : key_text);
            ++clicks;
        }

        Label& label_;
        const std::thread::id caller_ = std::this_thread::get_id();
    };

    class Swatch final : public Control {
    public:
        const char* on_observation_type() const noexcept override {
            return "swatch";
        }

        explicit Swatch(std::uint32_t rgb) noexcept
            : color_{static_cast<std::uint8_t>(rgb >> 16),
                     static_cast<std::uint8_t>(rgb >> 8),
                     static_cast<std::uint8_t>(rgb), 255} {}

    private:
        void on_draw(const ControlDrawEvent& event) noexcept override {
            event.context.fill_rect({0, 0, event.size.width, event.size.height},
                                    color_);
        }

        Color color_;
    };

    ObservationIdentity get_identity(const ObservationSnapshot& snapshot,
                                     const char* type) {
        for (const auto& control : snapshot.controls) {
            if (control.type == type) {
                return control.identity;
            }
        }
        return OBSERVATION_ROOT;
    }

    bool observed_mouse_click(const MainWindows& window,
                              const ObservationSnapshot& baseline,
                              const std::string& text) {
        std::vector<ObservationChange> changes;
        VF_CHECK(window.observation_changes(baseline.revision, changes) == OK);
        const auto button = get_identity(baseline, "button");
        const auto label = get_identity(baseline, "label");
        VF_CHECK(button != OBSERVATION_ROOT && label != OBSERVATION_ROOT);
        ObservationRevision action = 0;
        for (const auto& change : changes) {
            if (change.kind == ObservationChangeKind::ACTION &&
                change.identity == button && change.action == "click") {
                VF_CHECK(action == 0);
                action = change.revision;
            }
            if (change.kind == ObservationChangeKind::PROPERTY &&
                change.identity == label && change.property_name == "text" &&
                change.property_value == text) {
                VF_CHECK(action > baseline.revision &&
                         change.revision > action);
                return true;
            }
        }
        return false;
    }

    bool reattach_pressed_button(MainWindows& window,
                                 const NativeWindow& native,
                                 StatusButton& button, const Theme& theme) {
        const auto before = button.clicks.load();
        VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 42, 36));
        VF_CHECK(wait_until([&] {
            bool focused = false;
            return button.is_focused(focused) == OK && focused &&
                   native.has_color(37, 36, theme.pressed);
        }));
        VF_CHECK(window.detach(button) == OK);
        bool focused = true;
        VF_CHECK(button.is_focused(focused) == OK && !focused);
        VF_CHECK(window.attach(button) == OK);
        VF_CHECK(button.is_focused(focused) == OK && !focused);
        VF_CHECK(native.pointer(XCB_BUTTON_RELEASE, 42, 36));
        VF_CHECK(native.click(42, 36));
        VF_CHECK(wait_until([&] { return button.clicks > before; }));
        VF_CHECK(button.clicks == before + 1 &&
                 button.source == ButtonClickSource::MOUSE);
        return true;
    }

    bool progress_paints(MainWindows& window, const NativeWindow& native,
                         ProgressBar& progress, const Theme& theme) {
        VF_CHECK(progress.set_position({16, 128}) == OK);
        VF_CHECK(progress.set_size({160, 24}) == OK);
        VF_CHECK(progress.set_range(0, 100) == OK &&
                 progress.set_value(20) == OK);
        VF_CHECK(window.attach(progress) == OK);
        VF_CHECK(wait_until([&] {
            return native.has_color(38, 140, theme.accent) &&
                   native.has_color(127, 140, theme.track);
        }));
        VF_CHECK(progress.set_value(80) == OK);
        VF_CHECK(wait_until(
            [&] { return native.has_color(127, 140, theme.accent); }));
        return true;
    }

    bool check_box_input(MainWindows& window, const NativeWindow& native,
                         Option& check_box, StatusButton& button,
                         const Theme& theme) {
        VF_CHECK(check_box.set_position({16, 172}) == OK);
        VF_CHECK(check_box.set_size({180, 32}) == OK);
        VF_CHECK(check_box.set_text("Include details") == OK);
        VF_CHECK(window.attach(check_box) == OK);
        bool checked = true;
        VF_CHECK(check_box.is_checked(checked) == OK && !checked);
        VF_CHECK(
            wait_until([&] { return native.has_color(28, 183, theme.muted); }));

        VF_CHECK(native.click(26, 188));
        VF_CHECK(wait_until(
            [&] { return check_box.is_checked(checked) == OK && checked; }));
        VF_CHECK(wait_until(
            [&] { return native.has_color(28, 183, theme.accent); }));

        VF_CHECK(button.focus_if_unset() == OK);
        bool focused = false;
        VF_CHECK(check_box.is_focused(focused) == OK && focused);
        VF_CHECK(native.stroke(XK_Escape));
        VF_CHECK(wait_until([&] { return check_box.cancellations == 1; }));
        VF_CHECK(check_box.is_checked(checked) == OK && checked);
        VF_CHECK(check_box.disable() == OK);
        const auto before = button.clicks.load();
        VF_CHECK(native.click(26, 188) && native.click(42, 36));
        VF_CHECK(wait_until([&] { return button.clicks > before; }));
        VF_CHECK(button.clicks == before + 1);
        VF_CHECK(check_box.is_checked(checked) == OK && checked);
        VF_CHECK(wait_until(
            [&] { return native.has_color(28, 183, theme.disabled_text); }));
        return true;
    }

    constexpr std::uint32_t PARENT_COLOR = 0x446dd2;
    constexpr std::uint32_t CHILD_COLOR = 0x1a9d65;

    bool custom_drawing_and_clipping(MainWindows& window,
                                     const NativeWindow& native, Swatch& parent,
                                     Swatch& child, const Theme& theme) {
        VF_CHECK(parent.set_position({240, 128}) == OK);
        VF_CHECK(parent.set_size({50, 46}) == OK);
        VF_CHECK(child.set_position({27, 22}) == OK);
        VF_CHECK(child.set_size({60, 53}) == OK);
        VF_CHECK(window.attach(parent) == OK);
        VF_CHECK(window.attach(child, parent) == OK);
        VF_CHECK(wait_until([&] {
            return native.has_color(248, 138, PARENT_COLOR) &&
                   native.has_color(278, 160, CHILD_COLOR) &&
                   native.has_color(304, 160, theme.background) &&
                   native.has_color(278, 186, theme.background);
        }));
        VF_CHECK(child.hide() == OK);
        VF_CHECK(wait_until(
            [&] { return native.has_color(278, 160, PARENT_COLOR); }));
        VF_CHECK(child.show() == OK);
        VF_CHECK(wait_until(
            [&] { return native.has_color(278, 160, CHILD_COLOR); }));
        VF_CHECK(parent.hide() == OK);
        VF_CHECK(wait_until([&] {
            return native.has_color(248, 138, theme.background) &&
                   native.has_color(278, 160, theme.background);
        }));
        return true;
    }

    bool native_window_and_controls() {
        Label status;
        StatusButton button(status);
        ProgressBar progress;
        Option check_box;
        Swatch swatch_parent(PARENT_COLOR);
        Swatch swatch_child(CHILD_COLOR);
        MainWindows window;
        NativeWindow native;
        VF_CHECK(native.ready());
        const std::string title =
            "ViewFerry X11 test " + std::to_string(getpid());
        const std::string updated_title = title + " (worker updated)";

        VF_CHECK(window.construct() == OK);
        VF_CHECK(window.set_title(title) == OK);
        VF_CHECK(window.set_size(320, 200) == OK);
        Theme theme = light_theme();
        theme.background = 0xf9ebd7;
        theme.hover = theme.surface;
        VF_CHECK(window.set_theme(theme) == OK);
        VF_CHECK(window.show() == OK);
        VF_CHECK(wait_until(
            [&] { return native.find(title) && native.is_mapped(true); }));
        VF_CHECK(wait_until(
            [&] { return native.has_color(16, 82, theme.background); }));
        const auto blank = native.pixels(16, 82, 200, 42);
        VF_CHECK(!blank.empty());

        VF_CHECK(button.set_text("Activate") == OK);
        VF_CHECK(status.set_text("Waiting") == OK);
        VF_CHECK(status.set_position({16, 82}) == OK);
        VF_CHECK(status.set_size({200, 42}) == OK);
        VF_CHECK(window.attach(button) == OK);
        VF_CHECK(window.attach(status) == OK);
        LayoutConstraints layout;
        layout.left = layout.right = layout_pixels(16);
        layout.top = layout_pixels(18);
        layout.height = layout_pixels(36);
        VF_CHECK(window.set_layout(button, layout) == OK);

        std::vector<std::uint8_t> waiting_pixels;
        VF_CHECK(wait_until([&] {
            waiting_pixels = native.pixels(16, 82, 200, 42);
            return !waiting_pixels.empty() && waiting_pixels != blank;
        }));
        VF_CHECK(wait_until(
            [&] { return native.has_color(37, 36, theme.surface); }));

        ObservationSnapshot baseline;
        ObservationRevision cursor = 0;
        VF_CHECK(window.observation_subscribe(baseline, cursor) == OK &&
                 baseline.revision == cursor && baseline.controls.size() == 2);

        VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 42, 36));
        VF_CHECK(native.pointer(XCB_MOTION_NOTIFY, 8, 145));
        VF_CHECK(native.pointer(XCB_BUTTON_RELEASE, 8, 145));
        VF_CHECK(native.click(42, 36));
        VF_CHECK(wait_until([&] { return button.clicks >= 1; }));
        VF_CHECK(button.clicks == 1 &&
                 button.source == ButtonClickSource::MOUSE &&
                 button.ran_on_ui_thread && button.label_result == OK);
        VF_CHECK(observed_mouse_click(window, baseline, button.mouse_text));
        std::string text;
        VF_CHECK(status.text(text) == OK && text == button.mouse_text);
        VF_CHECK(wait_until([&] {
            const auto pixels = native.pixels(16, 82, 200, 42);
            return !pixels.empty() && pixels != blank &&
                   pixels != waiting_pixels;
        }));

        VF_CHECK(button.focus() == OK);
        VF_CHECK(native.stroke(XK_Escape));
        VF_CHECK(wait_until([&] { return button.cancellations == 1; }));
        VF_CHECK(button.clicks == 1);
        VF_CHECK(native.stroke(XK_space) && native.stroke(XK_Return));
        VF_CHECK(wait_until([&] { return button.clicks >= 3; }));
        VF_CHECK(button.clicks == 3 &&
                 button.source == ButtonClickSource::KEYBOARD &&
                 button.label_result == OK);
        VF_CHECK(status.text(text) == OK && text == button.key_text);

        ErrorCode title_result = ErrorCode::INVALID_STATE;
        ErrorCode label_result = ErrorCode::INVALID_STATE;
        std::thread worker([&] {
            title_result = window.set_title(updated_title);
            label_result = status.set_text("");
        });
        worker.join();
        VF_CHECK(title_result == OK && label_result == OK);
        VF_CHECK(window.title(text) == OK && text == updated_title);
        VF_CHECK(wait_until([&] { return native.has_title(updated_title); }));
        VF_CHECK(wait_until(
            [&] { return native.pixels(16, 82, 200, 42) == blank; }));

        VF_CHECK(native.resize(420, 250));
        VF_CHECK(wait_until([&] {
            unsigned width = 0;
            unsigned height = 0;
            ControlSize button_size = {};
            return window.size(width, height) == OK && width == 420 &&
                   height == 250 && button.size(button_size) == OK &&
                   button_size.width == 388 && button_size.height == 36;
        }));
        VF_CHECK(wait_until([&] {
            // Verify both the extended button and the newly exposed background.
            return native.has_color(397, 35, theme.surface) &&
                   native.has_color(414, 240, theme.background);
        }));

        VF_CHECK(reattach_pressed_button(window, native, button, theme));
        VF_CHECK(progress_paints(window, native, progress, theme));
        VF_CHECK(check_box_input(window, native, check_box, button, theme));
        VF_CHECK(custom_drawing_and_clipping(window, native, swatch_parent,
                                             swatch_child, theme));

        VF_CHECK(window.hide() == OK);
        VF_CHECK(wait_until([&] { return native.is_mapped(false); }));
        VF_CHECK(window.show() == OK);
        VF_CHECK(wait_until([&] { return native.is_mapped(true); }));
        VF_CHECK(button.disable() == OK);
        const auto before_close = button.clicks.load();
        VF_CHECK(native.click(42, 36));
        VF_CHECK(native.stroke(XK_space));

        // The close event follows the rejected input on the same connection.
        VF_CHECK(native.request_close());
        VF_CHECK(wait_until(
            [&] { return window.state() == MainWindowsState::CLOSING; }));
        VF_CHECK(window.wait_closed() == OK && button.clicks == before_close);
        VF_CHECK(wait_until([&] { return !native.exists(); }));
        bool attached = true;
        VF_CHECK(button.is_attached(attached) == OK && !attached);
        VF_CHECK(status.is_attached(attached) == OK && !attached);
        VF_CHECK(progress.is_attached(attached) == OK && !attached);
        VF_CHECK(check_box.is_attached(attached) == OK && !attached);
        VF_CHECK(swatch_child.is_attached(attached) == OK && !attached);
        VF_CHECK(swatch_parent.is_attached(attached) == OK && !attached);
        VF_CHECK(window.show() == ErrorCode::WINDOW_CLOSING);
        VF_CHECK(window.destruct() == OK &&
                 window.state() == MainWindowsState::EMPTY);
        return true;
    }
}  // namespace

int main() { return native_window_and_controls() ? 0 : 1; }
