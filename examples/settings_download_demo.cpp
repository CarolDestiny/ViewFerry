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

namespace {
    using namespace view_ferry;

    constexpr auto OK = ErrorCode::SUCCESS;

    class StartButton final : public Button {
    public:
        StartButton(TextEdit& destination, ComboBox& mirror, Slider& priority,
                    CheckBox& retry, MutableValueModel& progress,
                    MutableValueModel& status,
                    MutableItemModel& history) noexcept
            : destination_(destination),
              mirror_(mirror),
              priority_(priority),
              retry_(retry),
              progress_(progress),
              status_(status),
              history_(history) {}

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
            if (destination_.text(path) != OK || path.empty() ||
                mirror_.text(mirror) != OK || mirror.empty() ||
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
    Label history_title;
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
                      status_model, history);
    MainWindows window;

    LayoutConstraints title_layout;
    title_layout.left = layout_pixels(24.0f);
    title_layout.top = layout_pixels(20.0f);
    title_layout.width = layout_pixels(500.0f);
    title_layout.height = layout_pixels(32.0f);

    LayoutConstraints row_layout;
    row_layout.left = layout_pixels(24.0f);
    // Keep the label column separate from the value column. The previous
    // width overlapped the value controls by 60 logical pixels, so the label
    // child could cover the left side of a ComboBox or Slider.
    row_layout.width = layout_pixels(130.0f);
    row_layout.height = layout_pixels(32.0f);

    LayoutConstraints destination_row = row_layout;
    destination_row.top = layout_pixels(72.0f);
    LayoutConstraints mirror_row = row_layout;
    mirror_row.top = layout_pixels(116.0f);
    LayoutConstraints priority_row = row_layout;
    priority_row.top = layout_pixels(160.0f);
    LayoutConstraints retry_row = row_layout;
    retry_row.top = layout_pixels(204.0f);

    LayoutConstraints value_layout = row_layout;
    value_layout.left = layout_pixels(170.0f);
    value_layout.width = layout_pixels(330.0f);

    LayoutConstraints destination_value = value_layout;
    destination_value.top = layout_pixels(72.0f);
    LayoutConstraints mirror_value = value_layout;
    mirror_value.top = layout_pixels(116.0f);
    LayoutConstraints priority_value = value_layout;
    priority_value.top = layout_pixels(160.0f);
    LayoutConstraints retry_value = value_layout;
    retry_value.top = layout_pixels(204.0f);

    LayoutConstraints status_layout;
    status_layout.left = layout_pixels(24.0f);
    status_layout.top = layout_pixels(242.0f);
    status_layout.width = layout_pixels(476.0f);
    status_layout.height = layout_pixels(32.0f);

    LayoutConstraints progress_layout = status_layout;
    progress_layout.top = layout_pixels(280.0f);
    progress_layout.height = layout_pixels(24.0f);

    LayoutConstraints start_layout = status_layout;
    start_layout.top = layout_pixels(320.0f);
    start_layout.width = layout_pixels(220.0f);
    start_layout.height = layout_pixels(40.0f);

    LayoutConstraints history_heading = status_layout;
    history_heading.top = layout_pixels(372.0f);
    LayoutConstraints history_rows = status_layout;
    history_rows.top = layout_pixels(410.0f);
    history_rows.height = layout_pixels(84.0f);

    if (window.construct() != OK ||
        window.set_title("ViewFerry Settings and Download") != OK ||
        window.set_size(524, 518) != OK || panel.set_size({524, 518}) != OK ||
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
        panel.add_child(title, title_layout) != OK ||
        panel.add_child(destination_label, destination_row) != OK ||
        panel.add_child(destination, destination_value) != OK ||
        panel.add_child(mirror_label, mirror_row) != OK ||
        panel.add_child(mirror, mirror_value) != OK ||
        panel.add_child(priority_label, priority_row) != OK ||
        panel.add_child(priority, priority_value) != OK ||
        panel.add_child(retry_label, retry_row) != OK ||
        panel.add_child(retry, retry_value) != OK ||
        panel.add_child(status, status_layout) != OK ||
        panel.add_child(progress, progress_layout) != OK ||
        panel.add_child(start, start_layout) != OK ||
        panel.add_child(history_title, history_heading) != OK ||
        panel.add_child(completed, history_rows) != OK ||
        window.attach(panel) != OK || (!smoke && window.show() != OK)) {
        return 1;
    }

    if (smoke) {
        if (mirror.set_text("Local mirror") != OK || !start.start()) {
            return 1;
        }
        start.wait();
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
