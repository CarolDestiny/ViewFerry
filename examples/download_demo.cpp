// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <chrono>
#include <thread>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/progress_bar.hpp>

namespace {
    using namespace view_ferry;

    class DownloadJob final {
    public:
        DownloadJob(ProgressBar& progress, Button& status) noexcept
            : progress_(progress), status_(status) {}

        ~DownloadJob() noexcept { join(); }

        DownloadJob(const DownloadJob&) = delete;
        DownloadJob& operator=(const DownloadJob&) = delete;

        void start() noexcept {
            bool expected = false;
            if (!started_.compare_exchange_strong(expected, true)) {
                return;
            }

            status_.set_text("Downloading simulated file...");
            try {
                worker_ = std::thread(&DownloadJob::run, this);
            } catch (...) {
                started_.store(false);
                status_.set_text("Unable to start download");
            }
        }

        void cancel() noexcept { cancelled_.store(true); }

        void join() noexcept {
            cancel();
            if (worker_.joinable()) {
                worker_.join();
            }
        }

    private:
        void run() noexcept {
            for (unsigned int value = 0; value <= 100u; value += 2u) {
                if (cancelled_.load()) {
                    return;
                }
                progress_.set_value(value);
                std::this_thread::sleep_for(std::chrono::milliseconds(80));
            }
            if (!cancelled_.load()) {
                status_.set_text("Download complete");
            }
        }

        ProgressBar& progress_;
        Button& status_;
        std::atomic<bool> started_{false};
        std::atomic<bool> cancelled_{false};
        std::thread worker_;
    };

    class StartDownloadButton final : public Button {
    public:
        explicit StartDownloadButton(DownloadJob& job) noexcept : job_(job) {}

    private:
        void on_click(const ButtonClickEvent&) noexcept override {
            job_.start();
            disable();
        }

        DownloadJob& job_;
    };
}  // namespace

int main() {
    using namespace view_ferry;

    ProgressBar progress;
    Button status;
    DownloadJob job(progress, status);
    StartDownloadButton start(job);
    MainWindows window;
    constexpr auto OK = ErrorCode::SUCCESS;

    if (window.construct() != OK ||
        window.set_title("ViewFerry Download Demo") != OK ||
        window.set_size(520, 260) != OK ||
        start.set_text("Start simulated download") != OK ||
        start.set_position({32, 32}) != OK || start.set_size({210, 42}) != OK ||
        status.set_text("Ready to download") != OK ||
        status.set_position({32, 92}) != OK ||
        status.set_size({456, 38}) != OK ||
        progress.set_position({32, 154}) != OK ||
        progress.set_size({456, 24}) != OK || window.attach(start) != OK ||
        window.attach(status) != OK || window.attach(progress) != OK ||
        window.show() != OK) {
        return 1;
    }

    const auto closed = window.wait_closed();
    job.join();
    return closed == OK && window.destruct() == OK ? 0 : 1;
}
