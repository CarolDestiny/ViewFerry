// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <chrono>
#include <cstring>
#include <thread>
#include <vector>
#include <view_ferry/button.hpp>
#include <view_ferry/check_box.hpp>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/control_binding.hpp>
#include <view_ferry/item_model.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/list_view.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/model.hpp>
#include <view_ferry/panel.hpp>
#include <view_ferry/progress_bar.hpp>
#include <view_ferry/slider.hpp>
#include <view_ferry/text_edit.hpp>
#include <view_ferry/value_model.hpp>

#include "responsive.hpp"

namespace {
    using namespace view_ferry;

    constexpr auto OK = ErrorCode::SUCCESS;

    class StartButton final : public Button {
    public:
        StartButton(TextEdit& destination, ComboBox& mirror, Slider& priority,
                    CheckBox& retry, MutableValueModel& progress,
                    MutableValueModel& status, MutableItemModel& history,
                    Label& details) noexcept
            : destination_(destination),
              mirror_(mirror),
              priority_(priority),
              retry_(retry),
              progress_(progress),
              status_(status),
              history_(history),
              details_(details) {}

        ~StartButton() noexcept override { stop(); }

        // Called by the UI or by the application during the hidden smoke test.
        bool start() noexcept {
            if (running_.exchange(true)) {
                return false;
            }
            wait();
            std::string path, mirror;
            int priority = 0;
            bool retry = false;
            const bool invalid_path =
                destination_.text(path) != OK || path.empty();
            const bool invalid_mirror =
                mirror_.text(mirror) != OK || mirror.empty();
            destination_.set_error(invalid_path);
            mirror_.set_error(invalid_mirror);
            if (invalid_path || invalid_mirror ||
                priority_.value(priority) != OK ||
                retry_.is_checked(retry) != OK) {
                write_status("Enter a destination and a mirror");
                running_ = false;
                return false;
            }
            disable();
            try {
                // Capture settings once. The user can edit the next job while
                // this one runs. No files or network connections are opened.
                const auto description = mirror + " / " + path + " / P" +
                                         std::to_string(priority) +
                                         (retry ? " / retry" : "");
                worker_ = std::thread(&StartButton::run, this, description);
                return true;
            } catch (...) {
                write_status("Unable to start download");
                enable();
                running_ = false;
                return false;
            }
        }

        void wait() noexcept {
            if (worker_.joinable()) {
                worker_.join();
            }
        }

        void stop() noexcept {
            cancelled_ = true;
            wait();
        }

    private:
        void on_click(const ButtonClickEvent&) noexcept override {
            (void)start();
        }

        void write_status(const char* text) noexcept {
            ModelValue value;
            value.kind = ModelValueKind::TEXT;
            try {
                value.text_value = text;
            } catch (...) {
                return;
            }
            ModelChange change;
            (void)status_.write(value, change);
        }

        void run(const std::string& description) noexcept {
            write_status("Downloading simulated file...");
            ModelValue amount;
            amount.kind = ModelValueKind::INTEGER;
            ModelChange change;
            bool success = true;
            for (int value = 0; value <= 100 && !cancelled_.load(); ++value) {
                amount.integer_value = value;
                if (progress_.write(amount, change) != OK) {
                    success = false;
                    break;
                }
                if (value != 100) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(16));
                }
            }
            if (!cancelled_.load()) {
                if (success) {
                    try {
                        ModelItem item;
                        item.key = std::to_string(history_.revision() + 1);
                        item.text = description;
                        success = history_.insert(0, item, change) == OK;
                        if (success) {
                            (void)details_.set_text("Latest: " + description);
                        }
                    } catch (...) {
                        success = false;
                    }
                }
                write_status(success ? "Download complete"
                                     : "Unable to save progress");
                enable();
            }
            // Once false, the UI can join without waiting for any UI request.
            running_ = false;
        }

        TextEdit& destination_;
        ComboBox& mirror_;
        Slider& priority_;
        CheckBox& retry_;
        MutableValueModel& progress_;
        MutableValueModel& status_;
        MutableItemModel& history_;
        Label& details_;
        std::atomic<bool> running_{false};
        std::atomic<bool> cancelled_{false};
        std::thread worker_;
    };
}  // namespace

int main(int argc, char** argv) {
    using namespace view_ferry;
    const bool smoke = argc == 2 && std::strcmp(argv[1], "--smoke") == 0;
    MutableItemModel history;
    ListView completed;
    Label history_title, details;
    Panel panel;
    Label title;
    Label destination_label;
    Label mirror_label;
    Label priority_label;
    Label retry_label;
    Label status;
    TextEdit destination;
    ComboBox mirror;
    Slider priority;
    CheckBox retry;
    ProgressBar progress;
    ModelValue initial_status;
    initial_status.kind = ModelValueKind::TEXT;
    initial_status.text_value = "Ready to download";
    MutableValueModel status_model(initial_status);
    ModelValue initial_amount;
    initial_amount.kind = ModelValueKind::INTEGER;
    MutableValueModel amount_model(initial_amount);
    TextBindingTarget<Label> status_target(status);
    IntegerBindingTarget<ProgressBar> amount_target(progress);
    ValueBinding status_binding, amount_binding;
    StartButton start(destination, mirror, priority, retry, amount_model,
                      status_model, history, details);
    ScrollView viewport;
    Panel heading, form;
    demo::ThemeButton theme_button;
    MainWindows window;
    theme_button.bind(window);

    using namespace demo;
    if (window.construct() != OK ||
        window.set_title("ViewFerry Settings and Download") != OK ||
        window.set_size(596, 550) != OK ||
        panel.set_flow_layout(column(20, 12)) != OK ||
        heading.set_flow_layout(row(390)) != OK ||
        form.set_flow_layout(grid(400)) != OK ||
        title.set_style(LabelStyle::TITLE) != OK ||
        history_title.set_style(LabelStyle::HEADING) != OK ||
        status.set_style(LabelStyle::MUTED) != OK ||
        theme_button.set_text("Dark theme") != OK ||
        title.set_text("Download settings") != OK ||
        destination_label.set_text("Destination") != OK ||
        mirror_label.set_text("Mirror") != OK ||
        priority_label.set_text("Priority") != OK ||
        retry_label.set_text("Recovery") != OK ||
        destination.set_text("downloads/viewferry.bin") != OK ||
        mirror.set_items(std::vector<std::string>{"Primary", "Mirror A",
                                                  "Mirror B"}) != OK ||
        mirror.set_editable(true) != OK || mirror.set_current_index(0) != OK ||
        priority.set_range(1, 5) != OK || priority.set_value(3) != OK ||
        priority.set_step(1) != OK ||
        retry.set_text("Retry on failure") != OK ||
        retry.set_checked(true) != OK ||
        history_title.set_text("Completed downloads") != OK ||
        completed.set_model(&history) != OK ||
        amount_binding.bind(amount_model, amount_target) != OK ||
        start.set_text("Start simulated download") != OK ||
        status_binding.bind(status_model, status_target) != OK ||
        heading.add_child(title, field(36)) != OK ||
        heading.add_child(theme_button, caption(128)) != OK ||
        form.add_child(destination_label, field(22)) != OK ||
        form.add_child(destination, field(36)) != OK ||
        form.add_child(mirror_label, field(22)) != OK ||
        form.add_child(mirror, field(36)) != OK ||
        form.add_child(priority_label, field(22)) != OK ||
        form.add_child(priority, band(32)) != OK ||
        form.add_child(retry_label, field(22)) != OK ||
        form.add_child(retry, field()) != OK ||
        panel.add_child(heading) != OK || panel.add_child(form) != OK ||
        panel.add_child(status, field(24)) != OK ||
        panel.add_child(progress, band(14)) != OK ||
        panel.add_child(start, field(38)) != OK ||
        panel.add_child(history_title) != OK ||
        details.set_style(LabelStyle::MUTED) != OK ||
        details.set_text("Finished tasks will appear here.") != OK ||
        panel.add_child(details) != OK ||
        panel.add_child(completed, band(96)) != OK ||
        !mount(window, viewport, panel) || (!smoke && window.show() != OK)) {
        return 1;
    }

    if (smoke) {
        bool invalid = false;
        if (destination.set_text("") != OK || start.start() ||
            destination.has_error(invalid) != OK || !invalid ||
            destination.set_text("downloads/viewferry.bin") != OK ||
            mirror.set_text("Local mirror") != OK || !start.start()) {
            return 1;
        }
        bool layout_ok = true;
        for (unsigned width : {320u, 640u, 380u, 720u}) {
            auto style = width < 400 ? dark_theme() : light_theme();
            style.font_size = width < 400 ? 18.0f : 14.0f;
            ControlPosition prompt = {}, editor = {};
            ControlSize label = {}, size = {};
            layout_ok =
                layout_ok && window.set_size(width, 360) == OK &&
                window.set_theme(style) == OK &&
                destination_label.set_text(
                    "Destination folder for the current download") == OK &&
                window.relayout() == OK &&
                destination_label.position(prompt) == OK &&
                destination_label.size(label) == OK &&
                destination.position(editor) == OK &&
                destination.size(size) == OK &&
                (width < 400 ? editor.y >= prompt.y + label.height
                             : editor.x >= prompt.x + label.width) &&
                editor.x + size.width <= static_cast<int>(width) - 40;
        }
        start.wait();
        if (!layout_ok || destination.has_error(invalid) != OK || invalid) {
            return 1;
        }
        unsigned int amount = 0;
        std::string message;
        ModelItem item;
        if (progress.value(amount) != OK || amount != 100 ||
            status.text(message) != OK || message != "Download complete" ||
            completed.set_current_index(0) != OK ||
            completed.selected_item(item) != OK ||
            item.text.find("Local mirror") != 0 ||
            amount_binding.last_error() != OK ||
            status_binding.last_error() != OK || window.close() != OK) {
            return 1;
        }
    }
    if (window.wait_closed() != OK) {
        return 1;
    }
    start.stop();
    status_binding.unbind();
    amount_binding.unbind();
    return window.destruct() == OK ? 0 : 1;
}
