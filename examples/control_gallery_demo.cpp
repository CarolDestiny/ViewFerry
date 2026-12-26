// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include <view_ferry/button.hpp>
#include <view_ferry/check_box.hpp>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/control.hpp>
#include <view_ferry/image.hpp>
#include <view_ferry/item_model.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/layout.hpp>
#include <view_ferry/list_view.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/menu_binding.hpp>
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

#include "gallery_chart.hpp"
#include "gallery_inputs.hpp"
#include "responsive.hpp"

namespace {
    using namespace view_ferry;

    constexpr ErrorCode OK = ErrorCode::SUCCESS;

    class ActionButton final : public Button {
    public:
        explicit ActionButton(std::function<void()> action) noexcept
            : action_(std::move(action)) {}

    private:
        void on_click(const ButtonClickEvent&) noexcept override { action_(); }
        std::function<void()> action_;
    };

    class GalleryList final : public ListView {
    public:
        explicit GalleryList(MutableItemModel& commands) noexcept
            : commands_(commands) {}

        bool prepare_commands() {
            const char* keys[] = {"add", "rename", "remove"};
            const char* labels[] = {"Add", "Rename", "Remove"};
            for (std::size_t i = 0; i < 3; ++i) {
                ModelItem item;
                item.key = keys[i];
                item.text = labels[i];
                item.enabled = i == 0;
                ModelChange change;
                if (commands_.insert(i, item, change) != OK) {
                    return false;
                }
            }
            return true;
        }

    private:
        void on_selection_changed(std::size_t selected) noexcept override {
            // Only the window thread changes these commands after setup.
            for (std::size_t i = 1; i < 3; ++i) {
                ModelItem item;
                ModelChange change;
                if (commands_.item(i, item) != OK) {
                    break;
                }
                item.enabled = selected != NO_SELECTION;
                if (commands_.update(i, item, change) != OK) {
                    break;
                }
            }
        }

        MutableItemModel& commands_;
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
                    if (model_.insert(0, item, change) != OK ||
                        list_.set_current_index(0) != OK) {
                        (void)status_.set_text("Could not add item");
                        return;
                    }
                } else if (list_.current_index(index) != OK ||
                           index == ListView::NO_SELECTION) {
                    (void)status_.set_text("Select a list item first");
                    return;
                } else if (action.id == "remove") {
                    if (model_.remove(index, change) != OK ||
                        list_.refresh() != OK) {
                        (void)status_.set_text("Could not remove item");
                        return;
                    }
                } else if (action.id == "rename") {
                    ModelRevision version = 0;
                    std::vector<ModelItem> rows;
                    if (list_.selected_item(item) != OK ||
                        model_.snapshot(rows, version) != OK ||
                        index >= rows.size() || rows[index].key != item.key) {
                        (void)status_.set_text("Select the item again");
                        return;
                    }
                    rows[index].text = "Renamed " + std::to_string(version + 1);
                    if (model_.update_if_revision(index, rows[index], version,
                                                  change) != OK) {
                        (void)status_.set_text("Select the item again");
                        return;
                    }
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
        ProgressDriver(ProgressBar& progress, StatusBar& status,
                       const demo::TransferSpeed& speed) noexcept
            : progress_(progress), status_(status), speed_(speed) {}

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
                // 10 to 100 updates per second. The worker only reads the
                // form's atomic rate, never its window-thread state.
                const auto rate = speed_.rate();
                if (value != 100 && rate >= 10) {
                    std::this_thread::sleep_for(
                        std::chrono::milliseconds(1000 / rate));
                }
            }
            if (!cancelled_.load()) {
                (void)status_.set_text("Background task complete");
            }
            running_.store(false);
        }

        ProgressBar& progress_;
        StatusBar& status_;
        const demo::TransferSpeed& speed_;
        std::atomic<bool> cancelled_{false};
        std::atomic<bool> running_{false};
        std::thread worker_;
    };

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

int main(int argc, char** argv) {
    using namespace view_ferry;

    using namespace demo;
    const bool smoke = argc == 2 && std::strcmp(argv[1], "--smoke") == 0;
    ThemeButton theme_button;
    ScrollView viewport;
    Panel header, sections, inputs, feedback, demo_grid, tabs_column, scrolling,
        list_column, choices, toggle_row, toolbar_row, list_actions;
    Separator divider, section_rule;
    Panel canvas;
    Label heading;
    Label subtitle;
    Label status_text;
    StatusBar status_bar;
    MutableItemModel navigation_model;
    MutableItemModel commands;
    GalleryList navigation(commands);
    GalleryMenu menu(status_text, navigation_model, navigation);
    MenuBindingTarget menu_target(menu);
    ItemBinding menu_link;
    Label inputs_heading;
    Label feedback_heading;
    Label composition_heading;
    Label chart_heading;
    Label chart_hint;
    GalleryChart chart;
    Label text_edit_caption;
    Label combo_caption;
    Label progress_caption;
    Label scroll_caption;
    Label tab_caption;
    Label list_caption;
    Label interaction_hint;
    Label toggle_caption;
    Label slider_caption;

    TransferSummary summary(subtitle);
    MutableValueModel file(file_name("viewferry.zip"));
    FileName text_edit(summary, file);
    TextEditBindingTarget name_target(text_edit);
    ValueBinding name_link;
    MutableItemModel mirrors;
    Mirror combo_box(summary);
    ComboBoxBindingTarget mirror_target(combo_box);
    ItemBinding mirror_link;
    AllowCustomMirror check_box(combo_box, interaction_hint);
    TransferSpeed slider(slider_caption);
    SpeedFormat radio_button(slider, true);
    SpeedFormat fraction(slider, false);
    LimitSpeed toggle_switch(slider);
    ActionButton basic_button([&]() noexcept {
        if (slider.set_value(64) == OK &&
            toggle_switch.set_checked(true) == OK) {
            slider.set_limited(true);
        }
    });
    ProgressBar progress_bar;
    ProgressDriver progress_driver(progress_bar, status_bar, slider);
    ActionButton start_button([&]() noexcept { progress_driver.start(); });

    ScrollView scroll_view;
    Panel scroll_content;
    Label scroll_item_one;
    Label scroll_item_two;
    Label scroll_item_three;
    Separator scroll_separator;

    GalleryTabs tabs(scroll_view);
    Panel preview_page;
    Panel details_page;
    Label preview_label;
    Label details_label;

    Toolbar toolbar;
    ActionButton toolbar_button_one([&]() noexcept { tabs.select(0); });
    ActionButton toolbar_button_two([&]() noexcept { tabs.select(1); });
    Image image;
    if (!add_model_items(navigation_model)) {
        return 1;
    }

    MainWindows window;
    theme_button.bind(window);
    auto menu_slot = caption(100);
    menu_slot.min_height = 120;
    constexpr int page_padding = 16;
    constexpr int inputs_breakpoint = 600;
    if (window.construct() != OK ||
        window.set_title("ViewFerry Control Gallery") != OK ||
        window.set_size(844, 672) != OK ||
        theme_button.set_text("Dark theme") != OK ||
        heading.set_style(LabelStyle::TITLE) != OK ||
        heading.set_text("Control gallery") != OK ||
        subtitle.set_style(LabelStyle::MUTED) != OK ||
        summary.file("viewferry.zip") != OK ||
        summary.mirror("Primary") != OK ||
        inputs_heading.set_style(LabelStyle::HEADING) != OK ||
        feedback_heading.set_style(LabelStyle::HEADING) != OK ||
        composition_heading.set_style(LabelStyle::HEADING) != OK ||
        chart_heading.set_style(LabelStyle::HEADING) != OK ||
        chart_heading.set_text("Sample throughput") != OK ||
        chart_hint.set_style(LabelStyle::MUTED) != OK ||
        chart_hint.set_text("Right-click the chart or press Shift+F10 to "
                            "change its style and grid.") != OK ||
        interaction_hint.set_style(LabelStyle::MUTED) != OK ||
        status_text.set_style(LabelStyle::MUTED) != OK ||
        status_text.set_text("Select an item to edit it.") != OK ||
        status_bar.set_text("Ready for a background task") != OK ||
        status_bar.set_progress_visible(false) != OK ||
        inputs_heading.set_text("Transfer settings") != OK ||
        feedback_heading.set_text("Speed and progress") != OK ||
        composition_heading.set_text("Containers and live data") != OK ||
        interaction_hint.set_text(
            "Press F4 to choose a mirror, or type your own.") != OK ||
        text_edit_caption.set_text("File name  /  TextEdit") != OK ||
        combo_caption.set_text("Mirror  /  ComboBox") != OK ||
        toggle_caption.set_text("Limit speed") != OK ||
        progress_caption.set_text("Background progress") != OK ||
        scroll_caption.set_text("ScrollView and Image") != OK ||
        list_caption.set_text("Menu and ListView") != OK ||
        tab_caption.set_text("TabView and Toolbar") != OK ||
        name_link.bind(file, name_target) != OK || !load_mirrors(mirrors) ||
        mirror_link.bind(mirrors, mirror_target) != OK ||
        combo_box.set_editable(true) != OK ||
        combo_box.set_current_index(0) != OK ||
        check_box.set_text("Allow custom mirrors") != OK ||
        check_box.set_checked(true) != OK ||
        radio_button.set_group("format") != OK ||
        fraction.set_group("format") != OK ||
        radio_button.set_text("Percent") != OK ||
        fraction.set_text("Fraction") != OK ||
        radio_button.set_checked(true) != OK ||
        toggle_switch.set_checked(true) != OK ||
        slider.set_range(10, 100) != OK || slider.set_value(64) != OK ||
        slider.update() != OK || basic_button.set_text("Reset speed") != OK ||
        progress_bar.set_range(0, 100) != OK ||
        progress_bar.set_value(0) != OK ||
        start_button.set_text("Run background task") != OK ||
        navigation.set_model(&navigation_model) != OK ||
        !navigation.prepare_commands() ||
        menu_link.bind(commands, menu_target) != OK ||
        scroll_item_one.set_text("Preview settings") != OK ||
        scroll_item_two.set_text("Shared controls") != OK ||
        scroll_item_three.set_text("Details below") != OK ||
        tabs.add_page(preview_page, "Preview") != OK ||
        tabs.add_page(details_page, "Details") != OK ||
        preview_label.set_text("Scroll to review settings") != OK ||
        details_label.set_text("Scroll to see details") != OK ||
        toolbar_button_one.set_text("Preview") != OK ||
        toolbar_button_two.set_text("Details") != OK ||
        image.set_pixels({96, 64}, make_gallery_image()) != OK ||
        canvas.set_flow_layout(column(page_padding, 8)) != OK ||
        header.set_flow_layout(row(370)) != OK ||
        header.add_child(heading, field(36)) != OK ||
        header.add_child(theme_button, caption(128)) != OK ||
        sections.set_flow_layout(grid(inputs_breakpoint)) != OK ||
        inputs.set_flow_layout(column()) != OK ||
        feedback.set_flow_layout(column()) != OK ||
        choices.set_flow_layout(grid(230)) != OK ||
        toggle_row.set_flow_layout(row(205)) != OK ||
        inputs.add_child(inputs_heading) != OK ||
        inputs.add_child(text_edit_caption) != OK ||
        inputs.add_child(text_edit, field(36)) != OK ||
        inputs.add_child(combo_caption) != OK ||
        inputs.add_child(combo_box, field(36)) != OK ||
        inputs.add_child(interaction_hint) != OK ||
        inputs.add_child(check_box, field(30)) != OK ||
        toggle_row.add_child(toggle_caption, field(30)) != OK ||
        toggle_row.add_child(toggle_switch, caption(64)) != OK ||
        inputs.add_child(toggle_row) != OK ||
        feedback.add_child(feedback_heading) != OK ||
        feedback.add_child(slider_caption) != OK ||
        choices.add_child(radio_button, field(28)) != OK ||
        choices.add_child(fraction, field(28)) != OK ||
        feedback.add_child(choices) != OK ||
        feedback.add_child(slider, band(28)) != OK ||
        feedback.add_child(basic_button, field(34)) != OK ||
        feedback.add_child(progress_caption) != OK ||
        feedback.add_child(progress_bar, band(14)) != OK ||
        feedback.add_child(start_button, field(34)) != OK ||
        feedback.add_child(status_bar, field(32)) != OK ||
        sections.add_child(inputs) != OK ||
        sections.add_child(feedback) != OK ||
        preview_page.set_flow_layout(column(6)) != OK ||
        details_page.set_flow_layout(column(6)) != OK ||
        preview_page.add_child(preview_label) != OK ||
        details_page.add_child(details_label) != OK ||
        toolbar_row.set_flow_layout(grid(0)) != OK ||
        toolbar_row.add_child(toolbar_button_one, field(34)) != OK ||
        toolbar_row.add_child(toolbar_button_two, field(34)) != OK ||
        toolbar.add_item(toolbar_row, {}) != OK ||
        tabs_column.set_flow_layout(column()) != OK ||
        tabs_column.add_child(tab_caption) != OK ||
        tabs_column.add_child(tabs, band(96)) != OK ||
        tabs_column.add_child(toolbar, band(42)) != OK ||
        scroll_content.set_flow_layout(column(0, 12)) != OK ||
        scroll_content.add_child(scroll_item_one, field(34)) != OK ||
        scroll_content.add_child(scroll_item_two, field(34)) != OK ||
        scroll_content.add_child(scroll_separator, band(1)) != OK ||
        scroll_content.add_child(scroll_item_three, field(34)) != OK ||
        scroll_view.set_auto_size(true) != OK ||
        scroll_view.set_vertical_scrollbar(true) != OK ||
        scroll_view.set_content(scroll_content) != OK ||
        scrolling.set_flow_layout(column()) != OK ||
        scrolling.add_child(scroll_caption) != OK ||
        scrolling.add_child(scroll_view, band(84)) != OK ||
        scrolling.add_child(image, band(54)) != OK ||
        list_column.set_flow_layout(column()) != OK ||
        list_actions.set_flow_layout(row(220)) != OK ||
        list_actions.add_child(menu, menu_slot) != OK ||
        list_actions.add_child(navigation, band(120)) != OK ||
        list_column.add_child(list_caption) != OK ||
        list_column.add_child(list_actions) != OK ||
        list_column.add_child(status_text) != OK ||
        demo_grid.set_flow_layout(grid(740, 3)) != OK ||
        demo_grid.add_child(tabs_column) != OK ||
        demo_grid.add_child(scrolling) != OK ||
        demo_grid.add_child(list_column) != OK ||
        canvas.add_child(header) != OK || canvas.add_child(subtitle) != OK ||
        canvas.add_child(divider, band(1)) != OK ||
        canvas.add_child(sections) != OK ||
        canvas.add_child(section_rule, band(1)) != OK ||
        canvas.add_child(composition_heading) != OK ||
        canvas.add_child(demo_grid) != OK ||
        canvas.add_child(chart_heading) != OK ||
        canvas.add_child(chart_hint) != OK ||
        canvas.add_child(chart, band(136)) != OK ||
        !mount(window, viewport, canvas)) {
        return 1;
    }

    if (smoke) {
        for (unsigned width : {844u, 320u, 575u, 643u, 644u, 944u}) {
            auto style = width == 320 ? dark_theme() : light_theme();
            style.font_size = width == 320 ? 18.0f : 14.0f;
            ControlPosition left = {}, right = {}, chart_origin = {},
                            hint_origin = {};
            ControlSize chart_size = {}, hint_size = {};
            ControlSize size = {}, extent = {}, available = {};
            if (window.set_size(width, 430) != OK ||
                window.set_theme(style) != OK || inputs.position(left) != OK ||
                inputs.size(size) != OK || feedback.position(right) != OK ||
                viewport.content_size(extent) != OK ||
                viewport.viewport_size(available) != OK ||
                available.width > static_cast<int>(width) ||
                available.width < static_cast<int>(width) - 20 ||
                extent.width != available.width ||
                chart.position(chart_origin) != OK ||
                chart.size(chart_size) != OK ||
                chart_hint.position(hint_origin) != OK ||
                chart_hint.size(hint_size) != OK ||
                chart_origin.y < hint_origin.y + hint_size.height ||
                chart_origin.y + chart_size.height > extent.height ||
                chart_size.height != 136 ||
                chart_size.width != available.width - 2 * page_padding ||
                (available.width - 2 * page_padding < inputs_breakpoint
                     ? right.y < left.y + size.height
                     : right.x < left.x + size.width)) {
                return 1;
            }
        }
        ModelItem selected;
        std::size_t count = 0;
        if (menu.activate("rename") != ErrorCode::INVALID_STATE ||
            menu.activate("remove") != ErrorCode::INVALID_STATE ||
            menu.activate("add") != OK ||
            navigation.selected_item(selected) != OK ||
            selected.text != "Item 5" || menu.activate("rename") != OK ||
            navigation.selected_item(selected) != OK || selected.key != "5" ||
            selected.text != "Renamed 6" || menu.activate("remove") != OK ||
            navigation.item_count(count) != OK || count != 4 ||
            navigation_model.revision() != 7 ||
            menu.activate("rename") != ErrorCode::INVALID_STATE ||
            menu_link.applied_revision() != commands.revision() ||
            navigation.set_current_index(1) != OK ||
            menu.activate("rename") != OK ||
            navigation.selected_item(selected) != OK ||
            selected.key != "Build" || selected.text != "Renamed 8" ||
            tabs.set_current_index(1) != OK || window.close() != OK) {
            return 1;
        }
    } else if (window.show() != OK) {
        return 1;
    }

    (void)window.wait_closed();
    progress_driver.join();
    const auto result = window.destruct();
    return result == OK ? 0 : 1;
}
