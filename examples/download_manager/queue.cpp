// SPDX-License-Identifier: Apache-2.0

#include "queue.hpp"

#include <chrono>
#include <condition_variable>
#include <deque>
#include <limits>
#include <mutex>
#include <thread>
#include <utility>

namespace downloads {
    namespace {
        using view_ferry::ErrorCode;

        constexpr unsigned SIMULATED_FAILURE_PROGRESS = 40;
        constexpr unsigned COMPLETE_PROGRESS = 100;
        constexpr unsigned MAX_CONCURRENT_TASKS = 4;
        constexpr std::size_t MAX_LOG_ENTRIES = 64;

        bool has_text(const std::string& text) noexcept {
            return text.find_first_not_of(" \t\n\r") != std::string::npos;
        }
    }  // namespace

    struct Queue::Impl {
        explicit Impl(Wakeup* wakeup) : wakeup_(wakeup) {}

        void run() noexcept {
            std::unique_lock<std::mutex> lock(mutex_);
            using Clock = std::chrono::steady_clock;
            auto deadline = Clock::now() + period_;
            while (active_) {
                if (running_ == 0) {
                    changed_.wait(lock,
                                  [this] { return !active_ || running_ != 0; });
                    deadline = Clock::now() + period_;
                } else if (!changed_.wait_until(lock, deadline, [this] {
                               return !active_ || running_ == 0;
                           })) {
                    tick_locked();
                    // Relative waits accumulate OS timer rounding. Keep phase
                    // across normal ticks and skip bursts after a long stall.
                    deadline += period_;
                    const auto now = Clock::now();
                    if (deadline + period_ < now) deadline = now + period_;
                }
            }
        }

        void record_locked(const char* text, unsigned id = 0) noexcept {
            try {
                if (id == 0) {
                    log_.emplace_back(text);
                } else {
                    log_.push_back("#" + std::to_string(id) + " " + text);
                }
                ++log_sequence_;
                if (log_.size() > MAX_LOG_ENTRIES) {
                    log_.pop_front();
                }
            } catch (...) {
                // Best-effort diagnostics must not interrupt queue transitions.
            }
        }

        void publish_locked() noexcept {
            ++revision_;
            changed_.notify_one();
            if (wakeup_) {
                wakeup_->wake();
            }
        }

        void schedule_locked() noexcept {
            while (running_ < limit_) {
                Task* next = nullptr;
                for (auto& task : tasks_) {
                    if (task.state == State::QUEUED &&
                        (!next ||
                         task.options.priority > next->options.priority)) {
                        next = &task;
                    }
                }
                if (!next) {
                    return;
                }
                next->state = State::RUNNING;
                ++running_;
                record_locked("running", next->id);
            }
        }

        void reduce_running_locked() noexcept {
            while (running_ > limit_) {
                Task* next = nullptr;
                for (auto& task : tasks_) {
                    if (task.state == State::RUNNING &&
                        (!next ||
                         task.options.priority <= next->options.priority)) {
                        next = &task;
                    }
                }
                next->state = State::QUEUED;
                --running_;
                record_locked("returned to queue after reducing the limit",
                              next->id);
            }
        }

        void tick_locked() noexcept {
            for (auto& task : tasks_) {
                if (task.state != State::RUNNING) {
                    continue;
                }
                if (++task.substep < ticks_per_percent_) {
                    continue;
                }
                task.substep = 0;
                ++task.progress;
                if (task.progress == SIMULATED_FAILURE_PROGRESS &&
                    task.options.fail_once && task.attempt == 1) {
                    --running_;
                    task.state = State::FAILED;
                    record_locked("simulated failure", task.id);
                    if (task.options.auto_retry) {
                        retry_locked(task);
                        record_locked("automatic retry queued", task.id);
                    }
                } else if (task.progress == COMPLETE_PROGRESS) {
                    --running_;
                    task.state = State::COMPLETED;
                    record_locked("completed", task.id);
                }
            }
            schedule_locked();
            publish_locked();
        }

        static void retry_locked(Task& task) noexcept {
            task.state = State::QUEUED;
            task.progress = 0;
            task.substep = 0;
            ++task.attempt;
        }

        // Only start() and stop() need the lifecycle lock. The worker uses the
        // state lock, which stop() releases before joining the worker.
        std::mutex lifecycle_;
        mutable std::mutex mutex_;
        std::condition_variable changed_;
        std::thread worker_;
        Wakeup* wakeup_;
        bool active_ = false;
        std::chrono::milliseconds period_{16};
        unsigned ticks_per_percent_ = 1;
        std::vector<Task> tasks_;
        std::deque<std::string> log_;
        unsigned long long log_sequence_ = 0;
        unsigned limit_ = 2;
        unsigned running_ = 0;
        unsigned long long revision_ = 0;
    };

    Queue::Queue(Wakeup* wakeup) noexcept {
        try {
            impl_.reset(new Impl(wakeup));
        } catch (...) {
            // Public methods report the failed allocation.
        }
    }

    Queue::~Queue() noexcept { stop(); }

    ErrorCode Queue::start(unsigned tick_ms,
                           unsigned ticks_per_percent) noexcept {
        if (tick_ms == 0 || ticks_per_percent == 0) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lifecycle(impl_->lifecycle_);
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        if (impl_->active_) {
            return ErrorCode::ALREADY_CONSTRUCTED;
        }
        try {
            impl_->worker_ = std::thread(&Impl::run, impl_.get());
        } catch (...) {
            return ErrorCode::THREAD_START_FAILED;
        }
        impl_->period_ = std::chrono::milliseconds(tick_ms);
        if (ticks_per_percent != impl_->ticks_per_percent_) {
            for (auto& task : impl_->tasks_) {
                task.substep = static_cast<unsigned>(
                    static_cast<unsigned long long>(task.substep) *
                    ticks_per_percent / impl_->ticks_per_percent_);
            }
            impl_->ticks_per_percent_ = ticks_per_percent;
        }
        impl_->active_ = true;
        impl_->record_locked("Queue started");
        impl_->publish_locked();
        return ErrorCode::SUCCESS;
    }

    void Queue::stop() noexcept {
        if (!impl_) {
            return;
        }
        std::lock_guard<std::mutex> lifecycle(impl_->lifecycle_);
        {
            std::lock_guard<std::mutex> lock(impl_->mutex_);
            if (!impl_->active_) {
                return;
            }
            impl_->active_ = false;
            impl_->record_locked("Queue stopped");
            impl_->publish_locked();
        }
        impl_->worker_.join();
    }

    ErrorCode Queue::add(const Options& options, unsigned& id) noexcept {
        if (!has_text(options.destination) || !has_text(options.mirror) ||
            options.priority < 1 || options.priority > 5) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        if (!impl_->active_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        if (impl_->tasks_.size() >= std::numeric_limits<unsigned>::max()) {
            return ErrorCode::INVALID_STATE;
        }
        try {
            Task task;
            task.id = static_cast<unsigned>(impl_->tasks_.size()) + 1;
            task.options = options;
            impl_->tasks_.push_back(std::move(task));
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        id = impl_->tasks_.back().id;
        impl_->record_locked("added", id);
        impl_->schedule_locked();
        impl_->publish_locked();
        return ErrorCode::SUCCESS;
    }

    ErrorCode Queue::set_limit(unsigned limit) noexcept {
        if (limit == 0 || limit > MAX_CONCURRENT_TASKS) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        if (!impl_->active_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        if (limit != impl_->limit_) {
            try {
                const auto message =
                    "Maximum concurrent tasks set to " + std::to_string(limit);
                impl_->record_locked(message.c_str());
            } catch (...) {
                // Diagnostics are optional.
            }
            impl_->limit_ = limit;
            impl_->reduce_running_locked();
            impl_->schedule_locked();
            impl_->publish_locked();
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode Queue::pause(unsigned id) noexcept {
        return apply(id, Command::PAUSE);
    }

    ErrorCode Queue::resume(unsigned id) noexcept {
        return apply(id, Command::RESUME);
    }

    ErrorCode Queue::cancel(unsigned id) noexcept {
        return apply(id, Command::CANCEL);
    }

    ErrorCode Queue::retry(unsigned id) noexcept {
        return apply(id, Command::RETRY);
    }

    ErrorCode Queue::apply(unsigned id, Command command) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        if (!impl_->active_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        if (id == 0 || id > impl_->tasks_.size()) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        auto& task = impl_->tasks_[id - 1];
        const bool running = task.state == State::RUNNING;
        const bool queued = task.state == State::QUEUED;
        const bool paused = task.state == State::PAUSED;
        const char* message = nullptr;
        switch (command) {
            case Command::PAUSE:
                if (!running && !queued) {
                    return ErrorCode::INVALID_STATE;
                }
                task.state = State::PAUSED;
                message = "paused";
                break;
            case Command::RESUME:
                if (!paused) {
                    return ErrorCode::INVALID_STATE;
                }
                task.state = State::QUEUED;
                message = "resumed";
                break;
            case Command::CANCEL:
                if (!running && !queued && !paused) {
                    return ErrorCode::INVALID_STATE;
                }
                task.state = State::CANCELLED;
                message = "cancelled";
                break;
            case Command::RETRY:
                if (task.state != State::FAILED) {
                    return ErrorCode::INVALID_STATE;
                }
                Impl::retry_locked(task);
                message = "retry queued";
                break;
        }
        if (running) {
            --impl_->running_;
        }
        impl_->record_locked(message, id);
        impl_->schedule_locked();
        impl_->publish_locked();
        return ErrorCode::SUCCESS;
    }

    ErrorCode Queue::snapshot(Snapshot& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        try {
            Snapshot next;
            next.tasks = impl_->tasks_;
            next.log_sequence = impl_->log_sequence_;
            next.log.assign(impl_->log_.begin(), impl_->log_.end());
            next.limit = impl_->limit_;
            next.revision = impl_->revision_;
            result = std::move(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace downloads
