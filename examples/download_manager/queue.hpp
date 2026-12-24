// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_DOWNLOAD_MANAGER_QUEUE_HPP_
#define VIEW_FERRY_EXAMPLES_DOWNLOAD_MANAGER_QUEUE_HPP_

#include <memory>
#include <string>
#include <vector>
#include <view_ferry/error.hpp>

namespace downloads {
    enum class State { QUEUED, RUNNING, PAUSED, CANCELLED, FAILED, COMPLETED };

    struct Options {
        std::string destination;
        std::string mirror;
        int priority = 3;
        bool fail_once = false;
        bool auto_retry = false;
    };

    struct Task {
        unsigned id = 0;
        Options options;
        State state = State::QUEUED;
        unsigned progress = 0;
        unsigned substep = 0;
        unsigned attempt = 1;
    };

    struct Snapshot {
        std::vector<Task> tasks;
        std::vector<std::string> log;
        unsigned limit = 2;
        unsigned long long revision = 0;
        unsigned long long log_sequence = 0;
    };

    // A borrowed wake-up signal must outlive its queue. The callback runs
    // under the queue lock. It may notify a waiter and may not call Queue.
    class Wakeup {
    public:
        virtual void wake() noexcept = 0;

    protected:
        virtual ~Wakeup() noexcept = default;
    };

    // The application owns this queue across window lifetimes. All methods
    // can be called from any thread while the owner keeps the object alive.
    class Queue {
    public:
        explicit Queue(Wakeup* wakeup = nullptr) noexcept;
        ~Queue() noexcept;
        Queue(const Queue&) = delete;
        Queue& operator=(const Queue&) = delete;

        // Divide each percentage point into equal steps for smooth display.
        view_ferry::ErrorCode start(unsigned tick_ms = 16,
                                    unsigned ticks_per_percent = 1) noexcept;
        // Stop freezes current tasks and joins the worker. Starting again
        // continues those tasks with the new tick settings.
        void stop() noexcept;

        view_ferry::ErrorCode add(const Options& options,
                                  unsigned& id) noexcept;
        view_ferry::ErrorCode set_limit(unsigned limit) noexcept;
        view_ferry::ErrorCode pause(unsigned id) noexcept;
        view_ferry::ErrorCode resume(unsigned id) noexcept;
        view_ferry::ErrorCode cancel(unsigned id) noexcept;
        view_ferry::ErrorCode retry(unsigned id) noexcept;

        // Snapshots survive stop() and are consistent across tasks and log.
        view_ferry::ErrorCode snapshot(Snapshot& result) const noexcept;

    private:
        enum class Command { PAUSE, RESUME, CANCEL, RETRY };
        view_ferry::ErrorCode apply(unsigned id, Command command) noexcept;

        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
}  // namespace downloads

#endif  // VIEW_FERRY_EXAMPLES_DOWNLOAD_MANAGER_QUEUE_HPP_
