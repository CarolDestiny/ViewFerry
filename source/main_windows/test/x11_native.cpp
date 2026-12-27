// SPDX-License-Identifier: Apache-2.0

#include <unistd.h>

#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include <view_ferry/button.hpp>
#include <view_ferry/check_box.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/progress_bar.hpp>

#include "x11_test_window.hpp"

namespace {
    using namespace view_ferry;
    using view_ferry_test::NativeWindow;
    using view_ferry_test::wait_until;
    constexpr auto OK = ErrorCode::SUCCESS;

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return false;                                                 \
        }                                                                 \
    } while (false)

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

        std::atomic<int> x{0};
        std::atomic<int> y{0};
        std::atomic<int> up_x{0};
        std::atomic<unsigned> letters{0};
        std::atomic<std::uint32_t> last_letter{0};
        Control* focus_next = nullptr;
        std::atomic<int> wheel{0};
        std::atomic<int> menus{0};
        std::atomic<int> right_presses{0};
        std::atomic<int> middle_presses{0};
        std::atomic<bool> hovered{false};
        std::atomic<bool> handled{false};

        explicit Swatch(std::uint32_t rgb) noexcept
            : color_{static_cast<std::uint8_t>(rgb >> 16),
                     static_cast<std::uint8_t>(rgb >> 8),
                     static_cast<std::uint8_t>(rgb), 255} {}

    private:
        void on_draw(const ControlDrawEvent& event) noexcept override {
            event.context.fill_rect({0, 0, event.size.width, event.size.height},
                                    color_);
        }

        void on_key_down(const KeyEvent& key) noexcept override {
            if (key.key == XK_q && focus_next) {
                (void)focus_next->focus();
            }
        }
        void on_text_input(const TextInputEvent& input) noexcept override {
            last_letter = input.code_point;
            ++letters;
        }

        void on_mouse_enter() noexcept override { hovered = true; }
        void on_mouse_leave() noexcept override { hovered = false; }

        void on_mouse_move(const MouseEvent& event) noexcept override {
            x = event.position.x;
            y = event.position.y;
        }

        void on_mouse_down(const MouseEvent& event) noexcept override {
            if (event.button == MouseButton::RIGHT) {
                ++right_presses;
            } else if (event.button == MouseButton::MIDDLE) {
                ++middle_presses;
            }
        }

        void on_mouse_up(const MouseEvent& event) noexcept override {
            up_x = event.position.x;
        }

        bool on_mouse_wheel(int delta) noexcept override {
            wheel += delta;
            return handled;
        }

        bool on_context_menu(const ContextMenuEvent& event) noexcept override {
            if (event.keyboard ||
                (event.position.x == 11 && event.position.y == 10)) {
                ++menus;
            }
            return true;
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
        child.focus_next = &parent;
        VF_CHECK(window.attach(parent) == OK);
        VF_CHECK(window.attach(child, parent) == OK);
        VF_CHECK(wait_until([&] {
            return native.has_color(248, 138, PARENT_COLOR) &&
                   native.has_color(278, 160, CHILD_COLOR) &&
                   native.has_color(304, 160, theme.background) &&
                   native.has_color(278, 186, theme.background);
        }));
        VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 278, 160));
        VF_CHECK(wait_until([&] { return child.hovered.load(); }));
        VF_CHECK(native.pointer(XCB_MOTION_NOTIFY, 344, 224));
        VF_CHECK(wait_until(
            [&] { return child.x == 77 && child.y == 74 && !child.hovered; }));
        // The release is inside the child's own rectangle but clipped by
        // the parent. Keep its real coordinates without restoring hover.
        VF_CHECK(native.pointer(XCB_BUTTON_RELEASE, 315, 161));
        VF_CHECK(wait_until([&] { return child.up_x == 48; }));
        VF_CHECK(!child.hovered);
        parent.handled = true;
        VF_CHECK(native.wheel(278, 160, -1));
        VF_CHECK(wait_until([&] { return parent.wheel == -120; }));
        VF_CHECK(child.wheel == -120);
        child.handled = true;
        VF_CHECK(native.wheel(278, 160, 1));
        VF_CHECK(wait_until([&] { return child.wheel == 0; }));
        VF_CHECK(parent.wheel == -120);
        VF_CHECK(native.click(278, 160, XCB_BUTTON_INDEX_2));
        VF_CHECK(native.click(278, 160, XCB_BUTTON_INDEX_3));
        VF_CHECK(wait_until([&] { return child.menus == 1; }));
        VF_CHECK(child.middle_presses == 1 && child.right_presses == 1);
        VF_CHECK(child.focus() == OK);
        VF_CHECK(native.stroke(XK_F10, XCB_MOD_MASK_SHIFT));
        VF_CHECK(wait_until([&] { return child.menus == 2; }));
        VF_CHECK(native.stroke(XK_1, XCB_MOD_MASK_SHIFT));
        VF_CHECK(wait_until([&] { return child.last_letter == '!'; }));
        VF_CHECK(native.stroke(XK_g, XCB_MOD_MASK_LOCK));
        VF_CHECK(wait_until([&] { return child.last_letter == 'G'; }));
        VF_CHECK(native.stroke(XK_g, XCB_MOD_MASK_CONTROL) &&
                 native.stroke(XK_g, XCB_MOD_MASK_1) &&
                 native.stroke(XK_g, XCB_MOD_MASK_4));
        // The first key moves focus in on_key_down. Its text must not
        // follow focus or go back to the old target.
        VF_CHECK(native.stroke(XK_q) && native.stroke(XK_w));
        VF_CHECK(wait_until([&] { return parent.last_letter == 'w'; }));
        VF_CHECK(child.letters == 2 && parent.letters == 1);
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
