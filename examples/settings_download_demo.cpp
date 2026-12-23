// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <thread>
#include <vector>

#include <view_ferry/binding.hpp>
#include <view_ferry/button.hpp>
#include <view_ferry/check_box.hpp>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/model.hpp>
#include <view_ferry/value_model.hpp>
#include <view_ferry/panel.hpp>
#include <view_ferry/progress_bar.hpp>
#include <view_ferry/slider.hpp>
#include <view_ferry/text_edit.hpp>

namespace {
    using namespace view_ferry;

    class LabelValueTarget final : public ValueBindingTarget {
    public:
        explicit LabelValueTarget(Label& label) noexcept : label_(label) {}

        ErrorCode apply_value(const ModelValue& value,
                              ModelRevision) noexcept override {
            if (value.kind != ModelValueKind::TEXT) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            return label_.set_text(value.text_value);
        }

    private:
        Label& label_;
    };

    class DownloadJob final {
    public:
        DownloadJob(ProgressBar& progress, MutableValueModel& status) noexcept
            : progress_(progress), status_(status) {}

        ~DownloadJob() noexcept { join(); }

        DownloadJob(const DownloadJob&) = delete;
        DownloadJob& operator=(const DownloadJob&) = delete;

        void start() noexcept {
            bool expected = false;
            if (!started_.compare_exchange_strong(expected, true)) {
                return;
            }
            write_status("Downloading simulated file...");
            try {
                worker_ = std::thread(&DownloadJob::run, this);
            } catch (...) {
                started_.store(false);
                write_status("Unable to start download");
            }
        }

        void join() noexcept {
            cancelled_.store(true);
            if (worker_.joinable()) {
                worker_.join();
            }
        }

    private:
        void write_status(const char* text) noexcept {
            ModelValue value;
            value.kind = ModelValueKind::TEXT;
            value.text_value = text;
            ModelChange change;
            (void)status_.write(value, change);
        }

        void run() noexcept {
            // Keep the simulated transfer close to a display frame interval.
            // The old 80 ms cadence made the progress animation visibly
            // stutter even when the UI thread was healthy.
            for (unsigned int value = 0; value <= 100u; ++value) {
                if (cancelled_.load()) {
                    return;
                }
                progress_.set_value(value);
                Sleep(16);
            }
            if (!cancelled_.load()) {
                write_status("Download complete");
            }
        }

        ProgressBar& progress_;
        MutableValueModel& status_;
        std::atomic<bool> started_{false};
        std::atomic<bool> cancelled_{false};
        std::thread worker_;
    };

    class StartButton final : public Button {
    public:
        explicit StartButton(DownloadJob& job) noexcept : job_(job) {}

    protected:
        void on_click(const ButtonClickEvent&) noexcept override {
            job_.start();
            disable();
        }

    private:
        DownloadJob& job_;
    };
}  // namespace

int main() {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    MainWindows window;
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
    LabelValueTarget status_target(status);
    ValueBinding status_binding;
    DownloadJob job(progress, status_model);
    StartButton start(job);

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
    status_layout.top = layout_pixels(230.0f);
    status_layout.width = layout_pixels(476.0f);
    status_layout.height = layout_pixels(32.0f);

    LayoutConstraints progress_layout = status_layout;
    progress_layout.top = layout_pixels(270.0f);
    progress_layout.height = layout_pixels(24.0f);

    LayoutConstraints start_layout = status_layout;
    start_layout.top = layout_pixels(312.0f);
    start_layout.width = layout_pixels(220.0f);
    start_layout.height = layout_pixels(40.0f);

    if (window.construct() != OK || window.set_title("ViewFerry Settings and Download") != OK ||
        window.set_size(540, 390) != OK || panel.set_size({516, 350}) != OK ||
        title.set_text("Download settings") != OK ||
        destination_label.set_text("Destination") != OK ||
        mirror_label.set_text("Mirror") != OK ||
        priority_label.set_text("Priority") != OK ||
        retry_label.set_text("Retry on failure") != OK ||
        destination.set_text("downloads/viewferry.bin") != OK ||
        mirror.set_items(std::vector<std::string>{"Primary", "Mirror A", "Mirror B"}) != OK ||
        mirror.set_current_index(0) != OK || priority.set_range(1, 5) != OK ||
        priority.set_value(3) != OK || priority.set_step(1) != OK ||
        retry.set_text("Retry on failure") != OK || retry.set_checked(true) != OK ||
        status.set_text("Ready to download") != OK || start.set_text("Start simulated download") != OK ||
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
        panel.add_child(start, start_layout) != OK || window.attach(panel) != OK ||
        window.show() != OK) {
        status_binding.unbind();
        job.join();
        return 1;
    }

    while (window.state() == MainWindowsState::READY) {
        Sleep(50);
    }
    job.join();
    status_binding.unbind();
    return window.destruct() == OK ? 0 : 1;
}
