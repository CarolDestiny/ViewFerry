// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_GALLERY_TASK_HPP_
#define VIEW_FERRY_EXAMPLES_GALLERY_TASK_HPP_

#include <atomic>
#include <chrono>
#include <thread>
#include <vector>
#include <view_ferry/item_model.hpp>
#include <view_ferry/progress_bar.hpp>
#include <view_ferry/status_bar.hpp>

#include "gallery_inputs.hpp"

namespace demo {
    class ProgressDriver final {
    public:
        ProgressDriver(ProgressBar& progress, StatusBar& status,
                       const demo::TransferSpeed& speed,
                       MutableItemModel& rows) noexcept
            : progress_(progress),
              status_(status),
              speed_(speed),
              rows_(rows) {}

        ~ProgressDriver() noexcept { join(); }

        ProgressDriver(const ProgressDriver&) = delete;
        ProgressDriver& operator=(const ProgressDriver&) = delete;

        bool running() const noexcept { return running_.load(); }

        // Start on the window thread. The application joins after shutdown.
        bool start() noexcept {
            bool expected = false;
            if (!running_.compare_exchange_strong(expected, true)) {
                return false;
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
                return false;
            }
            return true;
        }

        void join() noexcept {
            cancelled_.store(true);
            if (worker_.joinable()) {
                worker_.join();
            }
            running_.store(false);
        }

    private:
        // The worker owns this reserved, disabled row. The user can add,
        // rename or remove other rows before the task finishes.
        class RunningRow final {
        public:
            explicit RunningRow(MutableItemModel& rows) noexcept : rows_(rows) {
                try {
                    ModelItem row;
                    row.key = "active-transfer";
                    row.text = "Task in progress";
                    row.enabled = false;
                    ModelChange change;
                    inserted_ =
                        rows_.insert(0, row, change) == ErrorCode::SUCCESS;
                } catch (...) {
                    // The transfer can still run without its list indicator.
                }
            }
            RunningRow(const RunningRow&) = delete;
            RunningRow& operator=(const RunningRow&) = delete;

            ~RunningRow() noexcept {
                if (!inserted_) return;
                std::vector<ModelItem> rows;
                ModelRevision revision = 0;
                while (rows_.snapshot(rows, revision) == ErrorCode::SUCCESS) {
                    std::size_t index = 0;
                    while (index < rows.size() &&
                           rows[index].key != "active-transfer") {
                        ++index;
                    }
                    if (index == rows.size()) return;
                    ModelChange change;
                    if (rows_.remove_if_revision(index, revision, change) !=
                        ErrorCode::INVALID_STATE)
                        return;
                }
            }

        private:
            MutableItemModel& rows_;
            bool inserted_ = false;
        };

        void run() noexcept {
            run_transfer();
            running_.store(false);
        }

        void run_transfer() noexcept {
            RunningRow indicator(rows_);
            using Clock = std::chrono::steady_clock;
            auto next = Clock::now();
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
                    // Preserve the requested rate across scheduler overshoot.
                    // Discard missed steps after a long stall.
                    const auto period =
                        std::chrono::microseconds(1000000 / rate);
                    next += period;
                    const auto now = Clock::now();
                    if (next + period < now) {
                        next = now + period;
                    }
                    std::this_thread::sleep_until(next);
                }
            }
            if (!cancelled_.load()) {
                (void)status_.set_text("Background task complete");
            }
        }

        ProgressBar& progress_;
        StatusBar& status_;
        const demo::TransferSpeed& speed_;
        MutableItemModel& rows_;
        std::atomic<bool> cancelled_{false};
        std::atomic<bool> running_{false};
        std::thread worker_;
    };
}  // namespace demo

#endif  // VIEW_FERRY_EXAMPLES_GALLERY_TASK_HPP_
