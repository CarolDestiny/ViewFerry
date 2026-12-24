// SPDX-License-Identifier: Apache-2.0

#include "queue.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>

namespace {
    using downloads::Options;
    using downloads::Queue;
    using downloads::Snapshot;
    using downloads::State;
    using view_ferry::ErrorCode;

    constexpr auto OK = ErrorCode::SUCCESS;

#define CHECK(expression)                                           \
    do {                                                            \
        if (!(expression)) {                                        \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, \
                         #expression);                              \
            return false;                                           \
        }                                                           \
    } while (false)

    class Counter final : public downloads::Wakeup {
    public:
        void wake() noexcept override { ++calls; }
        std::atomic<unsigned> calls{0};
    };

    Options options(int priority = 3) {
        Options result;
        result.destination = "downloads/example.bin";
        result.mirror = "Primary";
        result.priority = priority;
        return result;
    }

    template <typename Predicate>
    bool wait_for(Queue& queue, Snapshot& snapshot, Predicate predicate) {
        const auto deadline =
            std::chrono::steady_clock::now() + std::chrono::seconds(8);
        do {
            if (queue.snapshot(snapshot) != OK) {
                return false;
            }
            if (predicate(snapshot)) {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        } while (std::chrono::steady_clock::now() < deadline);
        return false;
    }

    bool validation_and_lifecycle() {
        Counter counter;
        Queue queue(&counter);
        unsigned id = 147;
        Snapshot state;
        CHECK(queue.snapshot(state) == OK && state.limit == 2 &&
              state.revision == 0 && state.tasks.empty());
        CHECK(queue.add(options(), id) == ErrorCode::NOT_CONSTRUCTED);
        CHECK(id == 147);
        CHECK(queue.start(0) == ErrorCode::INVALID_ARGUMENT);
        CHECK(queue.start(10, 0) == ErrorCode::INVALID_ARGUMENT);
        CHECK(queue.start(60000) == OK);
        CHECK(queue.start() == ErrorCode::ALREADY_CONSTRUCTED);
        auto empty = options();
        empty.destination = " \r\t";
        CHECK(queue.add(empty, id) == ErrorCode::INVALID_ARGUMENT);
        empty = options();
        empty.mirror.clear();
        CHECK(queue.add(empty, id) == ErrorCode::INVALID_ARGUMENT);
        CHECK(queue.add(options(0), id) == ErrorCode::INVALID_ARGUMENT);
        CHECK(queue.add(options(6), id) == ErrorCode::INVALID_ARGUMENT);
        CHECK(queue.set_limit(0) == ErrorCode::INVALID_ARGUMENT);
        CHECK(queue.set_limit(5) == ErrorCode::INVALID_ARGUMENT);
        CHECK(queue.cancel(0) == ErrorCode::INVALID_ARGUMENT);
        CHECK(queue.add(options(), id) == OK && id == 1);
        CHECK(queue.cancel(2) == ErrorCode::INVALID_ARGUMENT);
        CHECK(queue.resume(id) == ErrorCode::INVALID_STATE);
        CHECK(queue.retry(id) == ErrorCode::INVALID_STATE);
        CHECK(queue.snapshot(state) == OK && state.tasks.size() == 1 &&
              state.tasks.front().state == State::RUNNING);
        const auto previous_revision = state.revision;
        CHECK(previous_revision == counter.calls.load());
        const auto before_stop = std::chrono::steady_clock::now();
        queue.stop();
        CHECK(std::chrono::steady_clock::now() - before_stop <
              std::chrono::seconds(2));
        queue.stop();
        CHECK(queue.snapshot(state) == OK &&
              state.revision == previous_revision + 1 &&
              state.tasks.front().progress == 0);
        CHECK(counter.calls.load() == state.revision);
        CHECK(queue.pause(id) == ErrorCode::NOT_CONSTRUCTED);
        CHECK(queue.start(5) == OK);
        CHECK(wait_for(queue, state, [](const Snapshot& snapshot) {
            return snapshot.tasks.front().progress > 0;
        }));
        CHECK(state.tasks.front().attempt == 1);
        queue.stop();
        CHECK(queue.snapshot(state) == OK &&
              state.revision == counter.calls.load());
        return true;
    }

    bool priority_and_controls() {
        Queue queue;
        unsigned blocker = 0, low = 0, first = 0, second = 0;
        Snapshot state;
        CHECK(queue.start(60000) == OK);
        CHECK(queue.set_limit(1) == OK);
        CHECK(queue.add(options(), blocker) == OK);
        CHECK(queue.add(options(1), low) == OK);
        CHECK(queue.add(options(5), first) == OK);
        CHECK(queue.add(options(5), second) == OK);
        CHECK(blocker == 1 && low == 2 && first == 3 && second == 4);
        CHECK(queue.snapshot(state) == OK);
        CHECK(state.tasks[blocker - 1].state == State::RUNNING);
        CHECK(state.tasks[first - 1].state == State::QUEUED);
        CHECK(queue.pause(blocker) == OK);
        CHECK(queue.pause(low) == OK);
        CHECK(queue.pause(low) == ErrorCode::INVALID_STATE);
        CHECK(queue.snapshot(state) == OK);
        CHECK(state.tasks[blocker - 1].state == State::PAUSED);
        CHECK(state.tasks[low - 1].state == State::PAUSED);
        CHECK(state.tasks[first - 1].state == State::RUNNING);
        CHECK(state.tasks[second - 1].state == State::QUEUED);
        CHECK(queue.cancel(first) == OK);
        CHECK(queue.resume(low) == OK);
        CHECK(queue.set_limit(2) == OK);
        CHECK(queue.snapshot(state) == OK);
        CHECK(state.tasks[first - 1].state == State::CANCELLED);
        CHECK(state.tasks[second - 1].state == State::RUNNING);
        CHECK(state.tasks[low - 1].state == State::RUNNING);
        CHECK(queue.set_limit(1) == OK);
        CHECK(queue.snapshot(state) == OK && state.limit == 1);
        CHECK(state.tasks[second - 1].state == State::RUNNING);
        CHECK(state.tasks[low - 1].state == State::QUEUED);
        CHECK(queue.cancel(low) == OK);
        CHECK(queue.cancel(blocker) == OK);
        CHECK(queue.cancel(first) == ErrorCode::INVALID_STATE);
        return true;
    }

    bool progress_retained_after_requeue_and_pause() {
        Queue queue;
        unsigned first = 0, second = 0;
        Snapshot snapshot;
        static constexpr unsigned TICKS_PER_PERCENT = 8;
        CHECK(queue.start(75, TICKS_PER_PERCENT) == OK);
        CHECK(queue.add(options(5), first) == OK);
        CHECK(queue.add(options(1), second) == OK);
        CHECK(wait_for(queue, snapshot, [](const Snapshot& state) {
            return state.tasks[0].progress > 0 && state.tasks[1].progress > 0 &&
                   state.tasks[1].substep > 0 &&
                   state.tasks[1].substep < TICKS_PER_PERCENT;
        }));
        CHECK(queue.set_limit(1) == OK);
        CHECK(queue.snapshot(snapshot) == OK);
        const auto retained = snapshot.tasks[second - 1].progress;
        const auto retained_substep = snapshot.tasks[second - 1].substep;
        CHECK(retained > 0);
        CHECK(retained_substep < TICKS_PER_PERCENT);
        CHECK(snapshot.tasks[second - 1].state == State::QUEUED);
        CHECK(queue.pause(second) == OK);
        CHECK(queue.set_limit(2) == OK);
        CHECK(queue.snapshot(snapshot) == OK);
        CHECK(snapshot.tasks[second - 1].state == State::PAUSED);
        CHECK(snapshot.tasks[second - 1].progress == retained);
        CHECK(snapshot.tasks[second - 1].substep == retained_substep);
        CHECK(queue.resume(second) == OK);
        CHECK(wait_for(queue, snapshot,
                       [retained, retained_substep](const Snapshot& state) {
                           return state.tasks[1].progress > retained ||
                                  state.tasks[1].substep > retained_substep;
                       }));
        CHECK(snapshot.tasks[second - 1].attempt == 1);
        CHECK(snapshot.tasks[first - 1].attempt == 1);
        return true;
    }

    bool manual_and_automatic_retries() {
        Queue queue;
        Snapshot snapshot;
        unsigned manual = 0, automatic = 0, ordinary = 0;
        auto failure = options();
        failure.fail_once = true;
        CHECK(queue.start(5) == OK);
        CHECK(queue.set_limit(3) == OK);
        CHECK(queue.add(failure, manual) == OK);
        failure.auto_retry = true;
        CHECK(queue.add(failure, automatic) == OK);
        CHECK(queue.add(options(), ordinary) == OK);
        CHECK(wait_for(
            queue, snapshot, [manual, automatic](const Snapshot& state) {
                return state.tasks[manual - 1].state == State::FAILED &&
                       state.tasks[automatic - 1].attempt == 2;
            }));
        CHECK(snapshot.tasks[manual - 1].progress == 40);
        CHECK(snapshot.tasks[manual - 1].attempt == 1);
        CHECK(queue.retry(manual) == OK);
        CHECK(wait_for(queue, snapshot, [](const Snapshot& state) {
            for (const auto& task : state.tasks) {
                if (task.state != State::COMPLETED || task.progress != 100) {
                    return false;
                }
            }
            return true;
        }));
        CHECK(snapshot.tasks[manual - 1].attempt == 2);
        CHECK(snapshot.tasks[automatic - 1].attempt == 2);
        CHECK(snapshot.tasks[ordinary - 1].attempt == 1);
        CHECK(queue.retry(manual) == ErrorCode::INVALID_STATE);
        CHECK(queue.cancel(ordinary) == ErrorCode::INVALID_STATE);
        bool automatic_retry_logged = false;
        for (const auto& event : snapshot.log) {
            if (event ==
                "#" + std::to_string(automatic) + " automatic retry queued") {
                automatic_retry_logged = true;
            }
        }
        CHECK(automatic_retry_logged);
        return true;
    }

    bool concurrent_submission() {
        Queue queue;
        CHECK(queue.start(60000) == OK);
        CHECK(queue.set_limit(4) == OK);
        std::atomic<bool> added{true};
        std::thread writers[4];
        for (auto& writer : writers) {
            writer = std::thread([&queue, &added] {
                const auto task = options();
                for (unsigned index = 0; index < 32; ++index) {
                    unsigned id = 0;
                    if (queue.add(task, id) != OK || id == 0) {
                        added = false;
                    }
                }
            });
        }
        bool consistent = true;
        unsigned long long last_revision = 0;
        for (unsigned index = 0; index < 100; ++index) {
            Snapshot state;
            if (queue.snapshot(state) != OK || state.revision < last_revision ||
                state.log.size() > 64) {
                consistent = false;
                break;
            }
            last_revision = state.revision;
            unsigned running = 0;
            for (std::size_t i = 0; i < state.tasks.size(); ++i) {
                consistent = consistent && state.tasks[i].id == i + 1;
                if (state.tasks[i].state == State::RUNNING) {
                    ++running;
                }
            }
            consistent = consistent && running <= state.limit;
        }
        for (auto& writer : writers) {
            writer.join();
        }
        CHECK(added && consistent);
        Snapshot state;
        CHECK(queue.snapshot(state) == OK && state.tasks.size() == 128);
        CHECK(state.log.size() == 64 && state.log_sequence == 2 + 128 + 4);
        CHECK(state.log.back() == "#128 added");
        CHECK(state.tasks.back().id == 128);
        return true;
    }

    // Optional measurement. The automated suite makes no assumption about
    // the scheduler, the desktop compositor or the monitor refresh rate.
    bool measure_cadence() {
        using Clock = std::chrono::steady_clock;
        struct Probe final : downloads::Wakeup {
            std::condition_variable changed;
            std::mutex mutex;
            unsigned revisions = 0;
            Clock::time_point start, end;

            void wake() noexcept override {
                std::lock_guard<std::mutex> lock(mutex);
                ++revisions;
                // Start and add publish the first two revisions.
                if (revisions == 2) start = Clock::now();
                if (revisions == 102) {
                    end = Clock::now();
                    changed.notify_one();
                }
            }
        } probe;
        Queue queue(&probe);
        unsigned id = 0;
        CHECK(queue.start(16, 8) == OK && queue.add(options(), id) == OK);
        std::unique_lock<std::mutex> lock(probe.mutex);
        CHECK(probe.changed.wait_for(lock, std::chrono::seconds(10),
                                     [&] { return probe.revisions >= 102; }));
        const std::chrono::duration<double, std::milli> elapsed =
            probe.end - probe.start;
        std::printf("Mean queue update interval over 100 ticks: %.2f ms\n",
                    elapsed.count() / 100);
        return true;
    }
}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--cadence") == 0) {
        return measure_cadence() ? 0 : 1;
    }
    return validation_and_lifecycle() && priority_and_controls() &&
                   progress_retained_after_requeue_and_pause() &&
                   manual_and_automatic_retries() && concurrent_submission()
               ? 0
               : 1;
}
