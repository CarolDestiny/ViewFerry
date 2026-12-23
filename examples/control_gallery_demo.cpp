// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>
#include <view_ferry/button.hpp>
#include <view_ferry/check_box.hpp>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/control.hpp>
#include <view_ferry/drawing.hpp>
#include <view_ferry/image.hpp>
#include <view_ferry/item_model.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/layout.hpp>
#include <view_ferry/list_view.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/menu.hpp>
#include <view_ferry/panel.hpp>
#include <view_ferry/progress_bar.hpp>
#include <view_ferry/radio_button.hpp>
#include <view_ferry/scroll_view.hpp>
#include <view_ferry/separator.hpp>
#include <view_ferry/slider.hpp>
#include <view_ferry/status_bar.hpp>
#include <view_ferry/tab_view.hpp>
#include <view_ferry/text_edit.hpp>
#include <view_ferry/toggle_switch.hpp>
#include <view_ferry/toolbar.hpp>

namespace {
    using namespace view_ferry;

    constexpr ErrorCode OK = ErrorCode::SUCCESS;

    LayoutConstraints fixed_layout(int left, int top, int width, int height) {
        LayoutConstraints result;
        result.left = layout_pixels(static_cast<float>(left));
        result.top = layout_pixels(static_cast<float>(top));
        result.width = layout_pixels(static_cast<float>(width));
        result.height = layout_pixels(static_cast<float>(height));
        return result;
    }

    class Surface final : public Control {
    public:
        Surface(Color fill, Color border, int radius = 12) noexcept
            : fill_(fill), border_(border), radius_(radius) {}

    private:
        void on_draw(const ControlDrawEvent& event) noexcept override {
            const Rect bounds = {0, 0, event.size.width, event.size.height};
            (void)event.context.fill_rounded_rect(bounds, radius_, fill_);
            (void)event.context.draw_rounded_rect(bounds, radius_, border_, 1);
        }

        Color fill_;
        Color border_;
        int radius_;
    };

    using ButtonAction = void (*)(void* context) noexcept;

    class ActionButton final : public Button {
    public:
        ActionButton(ButtonAction action, void* context) noexcept
            : action_(action), context_(context) {}

    private:
        void on_click(const ButtonClickEvent&) noexcept override {
            if (action_) {
                action_(context_);
            }
        }

        ButtonAction action_;
        void* context_;
    };

    class GalleryMenu final : public Menu {
    public:
        GalleryMenu(Label& status) noexcept : status_(status) {}

    private:
        void on_action(const MenuAction& action) noexcept override {
            if (action.id == "controls") {
                (void)status_.set_text("Menu action: Controls");
            } else if (action.id == "models") {
                (void)status_.set_text("Menu action: Models");
            } else if (action.id == "remote") {
                (void)status_.set_text("Menu action: Remote-ready surface");
            }
        }

        Label& status_;
    };

    class ProgressDriver final {
    public:
        ProgressDriver(ProgressBar& progress, StatusBar& status) noexcept
            : progress_(progress), status_(status) {}

        ~ProgressDriver() noexcept { join(); }

        ProgressDriver(const ProgressDriver&) = delete;
        ProgressDriver& operator=(const ProgressDriver&) = delete;

        void start() noexcept {
            bool expected = false;
            if (!running_.compare_exchange_strong(expected, true)) {
                return;
            }
            cancelled_.store(false);
            (void)status_.set_text("Background task is running");
            (void)status_.set_progress_visible(true);
            try {
                worker_ = std::thread(&ProgressDriver::run, this);
            } catch (...) {
                running_.store(false);
                (void)status_.set_text("Could not start background task");
            }
        }

        void join() noexcept {
            cancelled_.store(true);
            if (worker_.joinable()) {
                worker_.join();
            }
            running_.store(false);
        }

    private:
        void run() noexcept {
            for (unsigned int value = 0; value <= 100; value += 2) {
                if (cancelled_.load()) {
                    return;
                }
                (void)progress_.set_value(value);
                (void)status_.set_progress(value);
                Sleep(45);
            }
            if (!cancelled_.load()) {
                (void)status_.set_text("Background task complete");
            }
            running_.store(false);
        }

        ProgressBar& progress_;
        StatusBar& status_;
        std::atomic<bool> cancelled_{false};
        std::atomic<bool> running_{false};
        std::thread worker_;
    };

    struct GalleryActions {
        ProgressDriver* progress = nullptr;
        StatusBar* status = nullptr;
        TabView* tabs = nullptr;
        Slider* slider = nullptr;
    };

    void start_progress(void* context) noexcept {
        static_cast<GalleryActions*>(context)->progress->start();
    }

    void show_preview_tab(void* context) noexcept {
        auto& actions = *static_cast<GalleryActions*>(context);
        (void)actions.tabs->set_current_index(0);
        (void)actions.status->set_text("TabView selected: Preview");
    }

    void show_details_tab(void* context) noexcept {
        auto& actions = *static_cast<GalleryActions*>(context);
        (void)actions.tabs->set_current_index(1);
        (void)actions.status->set_text("TabView selected: Details");
    }

    void read_slider_value(void* context) noexcept {
        auto& actions = *static_cast<GalleryActions*>(context);
        int value = 0;
        if (actions.slider->value(value) == ErrorCode::SUCCESS) {
            (void)actions.status->set_text("Slider value: " +
                                           std::to_string(value));
        }
    }

    void activate_remote_menu(void* context) noexcept {
        auto& menu = *static_cast<GalleryMenu*>(context);
        (void)menu.activate("remote", MenuActionSource::AGENT);
    }

    std::vector<std::uint8_t> make_gallery_image() {
        constexpr int width = 96;
        constexpr int height = 64;
        std::vector<std::uint8_t> pixels(
            static_cast<std::size_t>(width * height * 4));
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const auto offset =
                    static_cast<std::size_t>((y * width + x) * 4);
                const auto red = static_cast<std::uint8_t>(35 + x * 2);
                const auto green = static_cast<std::uint8_t>(92 + y * 2);
                const auto blue = static_cast<std::uint8_t>(190 - x);
                pixels[offset + 0] = blue;
                pixels[offset + 1] = green;
                pixels[offset + 2] = red;
                pixels[offset + 3] = 255;
            }
        }
        return pixels;
    }

    bool add_model_items(MutableItemModel& model) noexcept {
        const char* entries[] = {"Controls", "Models", "Observation",
                                 "Remote sync"};
        for (std::size_t index = 0; index < 4; ++index) {
            ModelItem item;
            item.key = entries[index];
            item.text = entries[index];
            ModelChange change;
            if (model.insert(index, item, change) != OK) {
                return false;
            }
        }
        return true;
    }
}  // namespace

int main() {
    using namespace view_ferry;

    MainWindows window;
    Panel canvas;
    Label heading;
    Label subtitle;
    Label component_count;
    Label status_text;
    StatusBar status_bar;
    MutableItemModel navigation_model;
    ListView navigation;
    GalleryMenu menu(status_text);
    Surface inputs_card({255, 255, 255, 255}, {226, 232, 240, 255});
    Surface feedback_card({255, 255, 255, 255}, {226, 232, 240, 255});
    Surface composition_card({255, 255, 255, 255}, {226, 232, 240, 255});
    Surface visual_card({255, 255, 255, 255}, {226, 232, 240, 255});

    Label inputs_heading;
    Label feedback_heading;
    Label composition_heading;
    Label visual_heading;
    Label text_edit_caption;
    Label combo_caption;
    Label selection_caption;
    Label progress_caption;
    Label image_caption;
    Label scroll_caption;
    Label tab_caption;
    Label toolbar_caption;
    Label interaction_hint;
    Label toggle_caption;
    Label slider_caption;
    Label menu_caption;
    Label navigation_caption;

    TextEdit text_edit;
    ComboBox combo_box;
    CheckBox check_box;
    RadioButton radio_button;
    ToggleSwitch toggle_switch;
    Slider slider;
    GalleryActions actions;
    ActionButton basic_button(read_slider_value, &actions);
    ProgressBar progress_bar;
    Separator separator;
    Label progress_label;
    ProgressDriver progress_driver(progress_bar, status_bar);
    ActionButton start_button(start_progress, &actions);

    ScrollView scroll_view;
    Panel scroll_content;
    Label scroll_item_one;
    Label scroll_item_two;
    Label scroll_item_three;
    Separator scroll_separator;

    TabView tabs;
    Panel preview_page;
    Panel details_page;
    Label preview_label;
    Label details_label;
    ActionButton preview_button(show_preview_tab, &actions);
    ActionButton details_button(show_details_tab, &actions);

    Toolbar toolbar;
    ActionButton toolbar_button_one(show_preview_tab, &actions);
    ActionButton toolbar_button_two(show_details_tab, &actions);
    Image image;
    ActionButton remote_button(activate_remote_menu, &menu);

    constexpr Color white = {255, 255, 255, 255};
    (void)white;

    if (!add_model_items(navigation_model)) {
        return 1;
    }

    actions.progress = &progress_driver;
    actions.status = &status_bar;
    actions.tabs = &tabs;
    actions.slider = &slider;

    constexpr unsigned int client_width = 1240;
    constexpr unsigned int client_height = 700;
    if (window.construct() != OK ||
        window.set_title("ViewFerry Control Gallery") != OK ||
        window.set_position(0, 0) != OK ||
        window.set_size(client_width, client_height) != OK ||
        canvas.set_size({1200, 660}) != OK ||
        heading.set_text("ViewFerry Control Gallery") != OK ||
        subtitle.set_text("Native D2D1 controls with composable ownership and "
                          "thread-safe updates") != OK ||
        component_count.set_text("18 controls · live + preview") != OK ||
        status_text.set_text(
            "Live controls accept mouse and keyboard input.") != OK ||
        status_bar.set_text("Ready") != OK ||
        status_bar.set_progress_visible(false) != OK ||
        inputs_heading.set_text("Interactive controls") != OK ||
        feedback_heading.set_text("Task feedback") != OK ||
        composition_heading.set_text("Containers and composition") != OK ||
        visual_heading.set_text("Control catalog") != OK ||
        interaction_hint.set_text(
            "Click ComboBox to cycle · drag Slider · use arrow keys") != OK ||
        text_edit_caption.set_text("TextEdit") != OK ||
        combo_caption.set_text("ComboBox") != OK ||
        selection_caption.set_text("CheckBox / RadioButton / ToggleSwitch") !=
            OK ||
        toggle_caption.set_text("ToggleSwitch") != OK ||
        slider_caption.set_text("Slider · drag continuously") != OK ||
        progress_caption.set_text("ProgressBar + StatusBar") != OK ||
        image_caption.set_text("Image") != OK ||
        scroll_caption.set_text("ScrollView") != OK ||
        tab_caption.set_text("TabView") != OK ||
        toolbar_caption.set_text("Toolbar") != OK ||
        menu_caption.set_text("Menu") != OK ||
        navigation_caption.set_text("ListView + ItemModel") != OK ||
        text_edit.set_text("Edit a value") != OK ||
        combo_box.set_items(std::vector<std::string>{"Primary", "Mirror A",
                                                     "Mirror B"}) != OK ||
        combo_box.set_current_index(0) != OK ||
        check_box.set_text("Enable notifications") != OK ||
        check_box.set_checked(true) != OK ||
        radio_button.set_text("Use native renderer") != OK ||
        radio_button.set_checked(true) != OK ||
        toggle_switch.set_checked(true) != OK ||
        slider.set_range(0, 100) != OK || slider.set_value(64) != OK ||
        basic_button.set_text("Read slider value") != OK ||
        progress_bar.set_range(0, 100) != OK ||
        progress_bar.set_value(64) != OK ||
        progress_label.set_text("64% ready") != OK ||
        start_button.set_text("Run background task") != OK ||
        remote_button.set_text("Trigger agent action") != OK ||
        navigation.set_model(&navigation_model) != OK ||
        navigation.set_current_index(0) != OK ||
        menu.set_items(std::vector<MenuItem>{
            {"controls", "Controls", MenuItemKind::COMMAND, true, true},
            {"models", "Models", MenuItemKind::COMMAND, true, false},
            {"split", "", MenuItemKind::SEPARATOR, false, false},
            {"remote", "Remote sync", MenuItemKind::COMMAND, true, false}}) !=
            OK ||
        scroll_content.set_size({340, 260}) != OK ||
        scroll_item_one.set_text("A Panel can own any Control") != OK ||
        scroll_item_two.set_text("ScrollView keeps content geometry") != OK ||
        scroll_item_three.set_text("Every update is routed safely") != OK ||
        tabs.add_page(preview_page, "Preview") != OK ||
        tabs.add_page(details_page, "Details") != OK ||
        preview_label.set_text(
            "Preview page\nNative controls stay composable") != OK ||
        details_label.set_text("Details page\nObservation-ready state") != OK ||
        preview_button.set_text("Preview") != OK ||
        details_button.set_text("Details") != OK ||
        toolbar_button_one.set_text("Preview") != OK ||
        toolbar_button_two.set_text("Details") != OK ||
        image.set_pixels({96, 64}, make_gallery_image()) != OK ||
        window.attach(canvas) != OK) {
        progress_driver.join();
        (void)window.destruct();
        return 1;
    }

    const auto add_root = [&](Control& control, int left, int top, int width,
                              int height) noexcept {
        const auto result =
            canvas.add_child(control, fixed_layout(left, top, width, height));
        return result == OK;
    };
    const auto add_card = [&](Surface& card, int left, int top, int width,
                              int height) noexcept {
        return add_root(card, left, top, width, height);
    };
    const auto place = [](Control& control, int left, int top, int width,
                          int height) noexcept {
        const auto position = control.set_position({left, top});
        const auto size = control.set_size({width, height});
        return position == OK && size == OK;
    };

    bool configured = add_root(heading, 24, 18, 520, 34) &&
                      add_root(subtitle, 24, 54, 760, 26) &&
                      add_root(component_count, 760, 24, 190, 30) &&
                      add_root(remote_button, 966, 18, 194, 38) &&
                      add_root(status_text, 24, 616, 760, 28) &&
                      add_card(inputs_card, 24, 96, 560, 250) &&
                      add_card(feedback_card, 604, 96, 572, 250) &&
                      add_card(composition_card, 24, 372, 560, 228) &&
                      add_card(visual_card, 604, 372, 572, 228);

    configured = configured && place(inputs_heading, 18, 16, 520, 30) &&
                 place(interaction_hint, 18, 44, 520, 24) &&
                 place(text_edit_caption, 18, 72, 250, 24) &&
                 place(text_edit, 18, 98, 250, 38) &&
                 place(combo_caption, 290, 72, 250, 24) &&
                 place(combo_box, 290, 98, 250, 38) &&
                 place(selection_caption, 18, 148, 520, 24) &&
                 place(check_box, 18, 174, 250, 36) &&
                 place(radio_button, 290, 174, 250, 36) &&
                 place(toggle_caption, 18, 198, 250, 22) &&
                 place(toggle_switch, 18, 220, 250, 28) &&
                 place(slider_caption, 290, 198, 250, 22) &&
                 place(slider, 290, 220, 250, 28) &&
                 place(feedback_heading, 18, 16, 536, 30) &&
                 place(basic_button, 18, 58, 180, 42) &&
                 place(start_button, 210, 58, 230, 42) &&
                 place(progress_caption, 18, 112, 536, 24) &&
                 place(progress_bar, 18, 140, 536, 24) &&
                 place(progress_label, 18, 172, 250, 28) &&
                 place(separator, 18, 208, 536, 2) &&
                 place(status_bar, 18, 220, 536, 28) &&
                 place(composition_heading, 18, 16, 524, 30) &&
                 place(scroll_caption, 18, 52, 260, 24) &&
                 place(scroll_view, 18, 78, 260, 132) &&
                 place(tab_caption, 300, 52, 242, 24) &&
                 place(tabs, 300, 78, 242, 132) &&
                 place(visual_heading, 18, 16, 536, 30) &&
                 place(toolbar_caption, 18, 52, 536, 24) &&
                 place(toolbar, 18, 78, 536, 46) &&
                 place(image_caption, 18, 132, 150, 24) &&
                 place(image, 18, 156, 150, 48) &&
                 place(menu_caption, 190, 132, 170, 24) &&
                 place(menu, 190, 156, 170, 48) &&
                 place(navigation_caption, 382, 132, 170, 24) &&
                 place(navigation, 382, 156, 170, 48) &&
                 place(toolbar_button_one, 12, 7, 150, 32) &&
                 place(toolbar_button_two, 174, 7, 150, 32);

    const auto nested_step = [&](ErrorCode result) noexcept {
        if (result != OK) {
            configured = false;
        }
    };
    nested_step(scroll_content.add_child(scroll_item_one,
                                         fixed_layout(16, 16, 300, 32)));
    nested_step(scroll_content.add_child(scroll_item_two,
                                         fixed_layout(16, 70, 300, 32)));
    nested_step(scroll_content.add_child(scroll_separator,
                                         fixed_layout(16, 116, 300, 2)));
    nested_step(scroll_content.add_child(scroll_item_three,
                                         fixed_layout(16, 142, 300, 48)));
    nested_step(scroll_view.set_content_size({340, 260}));
    nested_step(scroll_view.set_content(scroll_content));
    nested_step(
        preview_page.add_child(preview_label, fixed_layout(12, 16, 160, 48)));
    nested_step(
        details_page.add_child(details_label, fixed_layout(12, 16, 160, 48)));
    nested_step(
        preview_page.add_child(preview_button, fixed_layout(12, 82, 160, 38)));
    nested_step(
        details_page.add_child(details_button, fixed_layout(12, 82, 160, 38)));
    nested_step(
        toolbar.add_item(toolbar_button_one, fixed_layout(12, 8, 110, 32)));
    nested_step(
        toolbar.add_item(toolbar_button_two, fixed_layout(132, 8, 110, 32)));

    const auto attach_to = [&](Control& control, Control& parent) noexcept {
        const auto result = window.attach(control, parent);
        return result == OK;
    };
    configured = configured && attach_to(inputs_heading, inputs_card) &&
                 attach_to(interaction_hint, inputs_card) &&
                 attach_to(text_edit_caption, inputs_card) &&
                 attach_to(text_edit, inputs_card) &&
                 attach_to(combo_caption, inputs_card) &&
                 attach_to(combo_box, inputs_card) &&
                 attach_to(selection_caption, inputs_card) &&
                 attach_to(check_box, inputs_card) &&
                 attach_to(radio_button, inputs_card) &&
                 attach_to(toggle_caption, inputs_card) &&
                 attach_to(toggle_switch, inputs_card) &&
                 attach_to(slider_caption, inputs_card) &&
                 attach_to(slider, inputs_card) &&
                 attach_to(feedback_heading, feedback_card) &&
                 attach_to(basic_button, feedback_card) &&
                 attach_to(start_button, feedback_card) &&
                 attach_to(progress_caption, feedback_card) &&
                 attach_to(progress_bar, feedback_card) &&
                 attach_to(progress_label, feedback_card) &&
                 attach_to(separator, feedback_card) &&
                 attach_to(status_bar, feedback_card) &&
                 attach_to(composition_heading, composition_card) &&
                 attach_to(scroll_caption, composition_card) &&
                 attach_to(scroll_view, composition_card) &&
                 attach_to(tab_caption, composition_card) &&
                 attach_to(tabs, composition_card) &&
                 attach_to(visual_heading, visual_card) &&
                 attach_to(toolbar_caption, visual_card) &&
                 attach_to(toolbar, visual_card) &&
                 attach_to(image_caption, visual_card) &&
                 attach_to(image, visual_card) &&
                 attach_to(menu_caption, visual_card) &&
                 attach_to(menu, visual_card) &&
                 attach_to(navigation_caption, visual_card) &&
                 attach_to(navigation, visual_card);

    if (!configured || window.show() != OK) {
        progress_driver.join();
        (void)window.destruct();
        return 1;
    }

    while (window.state() == MainWindowsState::READY) {
        Sleep(50);
    }
    progress_driver.join();
    const auto result = window.destruct();
    return result == OK ? 0 : 1;
}
