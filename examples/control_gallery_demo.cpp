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
        bool on_tab_stop() const noexcept override { return false; }

        void on_draw(const ControlDrawEvent& event) noexcept override {
            const auto bounds = event.context.bounds();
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
        GalleryMenu(Label& status, MutableItemModel& model,
                    ListView& list) noexcept
            : status_(status), model_(model), list_(list) {}

    private:
        void on_action(const MenuAction& action) noexcept override {
            try {
                ModelChange change;
                ModelItem item;
                std::size_t index = ListView::NO_SELECTION;
                if (action.id == "add") {
                    item.key = std::to_string(model_.revision() + 1);
                    item.text = "Item " + item.key;
                    if (model_.insert(0, item, change) == OK) {
                        (void)list_.set_current_index(0);
                    }
                } else if (list_.current_index(index) != OK ||
                           index == ListView::NO_SELECTION) {
                    (void)status_.set_text("Select a list item first");
                    return;
                } else if (action.id == "remove") {
                    (void)model_.remove(index, change);
                } else if (model_.item(index, item) == OK) {
                    item.text =
                        "Renamed " + std::to_string(model_.revision() + 1);
                    (void)model_.update(index, item, change);
                }
                (void)status_.set_text("List revision " +
                                       std::to_string(model_.revision()));
            } catch (...) {
                (void)status_.set_text("List update failed");
            }
        }

        Label& status_;
        MutableItemModel& model_;
        ListView& list_;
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
            // A completed worker remains joinable until it is joined. Reap it
            // before assigning the next task thread.
            if (worker_.joinable()) {
                worker_.join();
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
            for (unsigned int value = 0; value <= 100; ++value) {
                if (cancelled_.load()) {
                    return;
                }
                (void)progress_.set_value(value);
                (void)status_.set_progress(value);
                Sleep(16);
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
        RadioButton* percent = nullptr;
        ScrollView* scroll = nullptr;
    };

    void start_progress(void* context) noexcept {
        static_cast<GalleryActions*>(context)->progress->start();
    }

    void show_preview_tab(void* context) noexcept {
        auto& actions = *static_cast<GalleryActions*>(context);
        (void)actions.tabs->set_current_index(0);
        (void)actions.scroll->set_scroll_offset({0, 0});
        (void)actions.status->set_text("TabView selected: Preview");
    }

    void show_details_tab(void* context) noexcept {
        auto& actions = *static_cast<GalleryActions*>(context);
        (void)actions.tabs->set_current_index(1);
        (void)actions.scroll->set_scroll_offset({0, 86});
        (void)actions.status->set_text("TabView selected: Details");
    }

    void read_slider_value(void* context) noexcept {
        auto& actions = *static_cast<GalleryActions*>(context);
        int value = 0;
        bool percent = false;
        if (actions.slider->value(value) == OK &&
            actions.percent->is_checked(percent) == OK) {
            try {
                (void)actions.status->set_text("Slider " +
                                               std::to_string(value) +
                                               (percent ? "%" : " / 100"));
            } catch (...) {
                (void)actions.status->set_text("Could not format value");
            }
        }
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
        const char* entries[] = {"Design", "Build", "Test", "Release"};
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
    GalleryMenu menu(status_text, navigation_model, navigation);
    Surface inputs_card({255, 255, 255, 255}, {226, 232, 240, 255});
    Surface feedback_card({255, 255, 255, 255}, {226, 232, 240, 255});
    Surface composition_card({255, 255, 255, 255}, {226, 232, 240, 255});

    Label inputs_heading;
    Label feedback_heading;
    Label composition_heading;
    Label text_edit_caption;
    Label combo_caption;
    Label selection_caption;
    Label progress_caption;
    Label scroll_caption;
    Label tab_caption;
    Label list_caption;
    Label interaction_hint;
    Label toggle_caption;
    Label slider_caption;

    TextEdit text_edit;
    ComboBox combo_box;
    CheckBox check_box;
    RadioButton radio_button;
    RadioButton fraction;
    ToggleSwitch toggle_switch;
    Slider slider;
    GalleryActions actions;
    ActionButton basic_button(read_slider_value, &actions);
    ProgressBar progress_bar;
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

    Toolbar toolbar;
    ActionButton toolbar_button_one(show_preview_tab, &actions);
    ActionButton toolbar_button_two(show_details_tab, &actions);
    Image image;
    if (!add_model_items(navigation_model)) {
        return 1;
    }

    actions.progress = &progress_driver;
    actions.status = &status_bar;
    actions.tabs = &tabs;
    actions.slider = &slider;
    actions.percent = &radio_button;
    actions.scroll = &scroll_view;

    // Keep the gallery usable on a small laptop or remote desktop. The
    // sections are arranged as a vertical showcase instead of requiring a
    // second column to remain visible after a resize.
    constexpr unsigned int client_width = 724;
    constexpr unsigned int client_height = 632;
    if (window.construct() != OK ||
        window.set_title("ViewFerry Control Gallery") != OK ||
        window.set_position(0, 0) != OK ||
        window.set_size(client_width, client_height) != OK ||
        canvas.set_size({724, 632}) != OK ||
        heading.set_text("ViewFerry Control Gallery") != OK ||
        subtitle.set_text("D2D1 controls · composable · thread-safe updates") !=
            OK ||
        component_count.set_text("Win32 + Direct2D") != OK ||
        status_text.set_text("Ready") != OK ||
        status_bar.set_text("Ready") != OK ||
        status_bar.set_progress_visible(false) != OK ||
        inputs_heading.set_text("Interactive controls") != OK ||
        feedback_heading.set_text("Task feedback") != OK ||
        composition_heading.set_text("Composition and live models") != OK ||
        interaction_hint.set_text("Type a mirror or press F4 to choose. Use "
                                  "Tab to move between controls.") != OK ||
        text_edit_caption.set_text("TextEdit") != OK ||
        combo_caption.set_text("Editable ComboBox") != OK ||
        selection_caption.set_text("CheckBox") != OK ||
        toggle_caption.set_text("Toggle") != OK ||
        slider_caption.set_text("Slider") != OK ||
        progress_caption.set_text("ProgressBar") != OK ||
        scroll_caption.set_text("ScrollView") != OK ||
        list_caption.set_text("Menu and ListView") != OK ||
        tab_caption.set_text("TabView and Toolbar") != OK ||
        text_edit.set_text("Edit a value") != OK ||
        combo_box.set_items(std::vector<std::string>{"Primary", "Mirror A",
                                                     "Mirror B"}) != OK ||
        combo_box.set_editable(true) != OK ||
        combo_box.set_current_index(0) != OK ||
        check_box.set_text("Enable notifications") != OK ||
        check_box.set_checked(true) != OK ||
        radio_button.set_group("format") != OK ||
        fraction.set_group("format") != OK ||
        radio_button.set_text("Percent") != OK ||
        fraction.set_text("Fraction") != OK ||
        radio_button.set_checked(true) != OK ||
        toggle_switch.set_checked(true) != OK ||
        slider.set_range(0, 100) != OK || slider.set_value(64) != OK ||
        basic_button.set_text("Read slider value") != OK ||
        progress_bar.set_range(0, 100) != OK ||
        progress_bar.set_value(64) != OK ||
        start_button.set_text("Run background task") != OK ||
        navigation.set_model(&navigation_model) != OK ||
        navigation.set_current_index(0) != OK ||
        menu.set_items(std::vector<MenuItem>{
            {"add", "Add", MenuItemKind::COMMAND, true, false},
            {"rename", "Rename", MenuItemKind::COMMAND, true, false},
            {"remove", "Remove", MenuItemKind::COMMAND, true, false}}) != OK ||
        scroll_content.set_size({166, 176}) != OK ||
        scroll_item_one.set_text("Preview settings") != OK ||
        scroll_item_two.set_text("Shared controls") != OK ||
        scroll_item_three.set_text("Details below") != OK ||
        tabs.add_page(preview_page, "Preview") != OK ||
        tabs.add_page(details_page, "Details") != OK ||
        preview_label.set_text("Preview page") != OK ||
        details_label.set_text("Details page") != OK ||
        toolbar_button_one.set_text("Preview") != OK ||
        toolbar_button_two.set_text("Details") != OK ||
        image.set_pixels({96, 64}, make_gallery_image()) != OK ||
        window.attach(canvas) != OK ||
        window.set_layout(canvas, LayoutConstraints{}) != OK) {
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

    bool configured = add_root(heading, 16, 6, 460, 26) &&
                      add_root(subtitle, 16, 32, 460, 24) &&
                      add_root(component_count, 490, 6, 218, 26) &&
                      add_root(status_text, 490, 32, 218, 24) &&
                      add_card(inputs_card, 16, 64, 692, 204) &&
                      add_card(feedback_card, 16, 278, 692, 114) &&
                      add_card(composition_card, 16, 402, 692, 214);

    configured =
        configured && place(inputs_heading, 16, 8, 660, 24) &&
        place(interaction_hint, 16, 32, 660, 22) &&
        place(text_edit_caption, 16, 58, 312, 22) &&
        place(text_edit, 16, 82, 312, 34) &&
        place(combo_caption, 356, 58, 320, 22) &&
        place(combo_box, 356, 82, 320, 34) &&
        place(selection_caption, 16, 124, 96, 30) &&
        place(check_box, 118, 124, 210, 30) &&
        place(radio_button, 356, 124, 150, 30) &&
        place(fraction, 516, 124, 160, 30) &&
        place(toggle_caption, 16, 162, 96, 30) &&
        place(toggle_switch, 118, 162, 64, 30) &&
        place(slider_caption, 356, 162, 60, 30) &&
        place(slider, 422, 162, 254, 30) &&
        place(feedback_heading, 16, 6, 660, 24) &&
        place(basic_button, 16, 34, 196, 34) &&
        place(start_button, 222, 34, 196, 34) &&
        place(progress_caption, 16, 78, 104, 24) &&
        place(progress_bar, 126, 80, 550, 20) &&
        place(status_bar, 428, 34, 248, 34) &&
        place(composition_heading, 16, 8, 660, 24) &&
        place(tab_caption, 16, 34, 202, 24) && place(tabs, 16, 64, 202, 80) &&
        place(toolbar, 16, 154, 202, 40) &&
        place(scroll_caption, 232, 34, 166, 24) &&
        place(scroll_view, 232, 64, 166, 90) &&
        place(image, 232, 164, 166, 30) &&
        place(list_caption, 412, 34, 264, 24) &&
        place(menu, 412, 64, 102, 90) && place(navigation, 524, 64, 152, 112);

    const auto nested_step = [&](ErrorCode result) noexcept {
        if (result != OK) {
            configured = false;
        }
    };
    nested_step(
        scroll_content.add_child(scroll_item_one, fixed_layout(4, 4, 158, 28)));
    nested_step(scroll_content.add_child(scroll_item_two,
                                         fixed_layout(4, 36, 158, 28)));
    nested_step(scroll_content.add_child(scroll_separator,
                                         fixed_layout(4, 72, 158, 2)));
    nested_step(scroll_content.add_child(scroll_item_three,
                                         fixed_layout(4, 98, 158, 30)));
    nested_step(scroll_view.set_content_size({166, 176}));
    nested_step(scroll_view.set_content(scroll_content));
    nested_step(
        preview_page.add_child(preview_label, fixed_layout(8, 8, 184, 28)));
    nested_step(
        details_page.add_child(details_label, fixed_layout(8, 8, 184, 28)));
    nested_step(
        toolbar.add_item(toolbar_button_one, fixed_layout(4, 4, 94, 32)));
    nested_step(
        toolbar.add_item(toolbar_button_two, fixed_layout(104, 4, 94, 32)));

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
                 attach_to(fraction, inputs_card) &&
                 attach_to(toggle_caption, inputs_card) &&
                 attach_to(toggle_switch, inputs_card) &&
                 attach_to(slider_caption, inputs_card) &&
                 attach_to(slider, inputs_card) &&
                 attach_to(feedback_heading, feedback_card) &&
                 attach_to(basic_button, feedback_card) &&
                 attach_to(start_button, feedback_card) &&
                 attach_to(progress_caption, feedback_card) &&
                 attach_to(progress_bar, feedback_card) &&
                 attach_to(status_bar, feedback_card) &&
                 attach_to(composition_heading, composition_card) &&
                 attach_to(scroll_caption, composition_card) &&
                 attach_to(scroll_view, composition_card) &&
                 attach_to(tab_caption, composition_card) &&
                 attach_to(tabs, composition_card) &&
                 attach_to(toolbar, composition_card) &&
                 attach_to(image, composition_card) &&
                 attach_to(list_caption, composition_card) &&
                 attach_to(menu, composition_card) &&
                 attach_to(navigation, composition_card);

    if (!configured || window.show() != OK) {
        progress_driver.join();
        (void)window.destruct();
        return 1;
    }

    (void)window.wait_closed();
    progress_driver.join();
    const auto result = window.destruct();
    return result == OK ? 0 : 1;
}
