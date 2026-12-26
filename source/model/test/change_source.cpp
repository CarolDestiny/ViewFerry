// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <chrono>
#include <future>
#include <thread>
#include <vector>
#include <view_ferry/model.hpp>

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    ModelChange value_change() noexcept {
        ModelChange change;
        change.kind = ModelChangeKind::VALUE;
        change.count = 1;
        return change;
    }

    struct Sequence final : ModelObserver {
        ModelRevision last = 0;
        bool ordered = true;

        void on_model_change(const ModelChange& change) noexcept override {
            ordered = ordered && change.revision == last + 1;
            last = change.revision;
        }
    };

    struct Reentrant final : ModelObserver {
        ModelChangeSource source;
        ModelSubscription token;
        int calls = 0;
        bool ok = true;

        void on_model_change(const ModelChange& change) noexcept override {
            ++calls;
            ok = ok && calls == 1 && change.revision == 1;
            auto next = value_change();
            ok = ok && source.record(next) == OK &&
                 source.notify_through(next.revision) == OK && calls == 1;
            token.reset();
        }
    };

    struct Gate final : ModelObserver {
        std::promise<void> entered;
        std::promise<void> release;
        std::atomic<int> calls{0};
        void on_model_change(const ModelChange&) noexcept override {
            if (++calls == 1) {
                entered.set_value();
                release.get_future().wait();
            }
        }
    };

    bool commit_boundary() {
        ModelChangeSource source;
        Sequence observer;
        ModelSubscription token;
        auto change = value_change();
        change.count = 0;
        change.revision = 42;
        if (source.subscribe(observer, token) != OK ||
            source.record(change) != ErrorCode::INVALID_ARGUMENT ||
            change.revision != 42 || source.revision() != 0) {
            return false;
        }
        change.count = 1;
        return source.record(change) == OK && change.revision == 1 &&
               source.record(change) == OK && change.revision == 2 &&
               source.notify_through(1) == OK && observer.last == 1 &&
               source.notify_through(2) == OK && observer.last == 2 &&
               observer.ordered;
    }

    bool serial_delivery() {
        Reentrant writer;
        Sequence other;
        ModelSubscription token;
        auto first = value_change();
        if (writer.source.subscribe(writer, writer.token) != OK ||
            writer.source.subscribe(other, token) != OK ||
            writer.source.record(first) != OK || writer.calls ||
            writer.source.notify_through(first.revision) != OK || !writer.ok ||
            writer.calls != 1 || writer.token.active() || !other.ordered ||
            other.last != 2) {
            return false;
        }

        // A new subscriber starts after the last record, even if the
        // previous writer has not reached notify_through() yet.
        Sequence late;
        late.last = 3;
        auto third = value_change();
        auto fourth = value_change();
        std::vector<ModelChange> history;
        return writer.source.record(third) == OK &&
               writer.source.subscribe(late, token) == OK &&
               writer.source.record(fourth) == OK &&
               writer.source.notify_through(5) == ErrorCode::INVALID_ARGUMENT &&
               writer.source.notify_through(4) == OK &&
               writer.source.notify_through(3) == OK && other.last == 2 &&
               late.last == 4 && late.ordered &&
               writer.source.changes_since(2, history) == OK &&
               history.size() == 2 && history[0].revision == 3 &&
               history[1].revision == 4 &&
               writer.source.changes_since(5, history) ==
                   ErrorCode::INVALID_ARGUMENT &&
               history.size() == 2;
    }

    bool cancel_during_delivery() {
        ModelChangeSource source;
        Gate gate;
        ModelSubscription token;
        auto next = value_change();
        if (source.subscribe(gate, token) != OK || source.record(next) != OK) {
            return false;
        }
        std::thread writer([&] { source.notify_through(1); });
        gate.entered.get_future().wait();
        const bool queued = source.record(next) == OK &&
                            source.notify_through(2) == OK && gate.calls == 1;
        auto cancel =
            std::async(std::launch::async, [&] { return token.reset(); });
        while (token.active()) {
            std::this_thread::yield();
        }
        const bool waiting = cancel.wait_for(std::chrono::milliseconds(20)) ==
                             std::future_status::timeout;
        gate.release.set_value();
        writer.join();
        return queued && waiting && cancel.get() == OK && gate.calls == 1;
    }

    bool delayed_first_writer() {
        struct Reader final : ModelObserver {
            ModelChangeSource source;
            ModelRevision last = 0;
            bool valid = true;

            void on_model_change(const ModelChange& change) noexcept override {
                std::vector<ModelChange> records;
                valid = valid && change.revision == last + 1 &&
                        source.revision() == 2 &&
                        source.changes_since(last, records) == OK &&
                        records.size() == 2 - last &&
                        records.front().revision == change.revision;
                last = change.revision;
            }
        } reader;
        ModelSubscription token;
        auto first = value_change();
        if (reader.source.subscribe(reader, token) != OK ||
            reader.source.record(first) != OK) {
            return false;
        }
        // The first writer has unlocked but hasn't sent the notification.
        bool published = false;
        std::thread second([&] {
            auto next = value_change();
            published = reader.source.record(next) == OK &&
                        reader.source.notify_through(next.revision) == OK;
        });
        second.join();
        return published && reader.last == 2 &&
               reader.source.notify_through(first.revision) == OK &&
               reader.last == 2 && reader.valid;
    }

    bool concurrent_delivery() {
        Sequence sequence;
        ModelSubscription token;
        {
            ModelChangeSource source;
            if (source.subscribe(sequence, token) != OK) {
                return false;
            }
            std::atomic<bool> ok{true};
            auto run = [&] {
                for (int i = 0; i < 1000; ++i) {
                    auto change = value_change();
                    if (source.record(change) != OK ||
                        source.notify_through(change.revision) != OK) {
                        ok = false;
                    }
                }
            };
            std::thread first(run), second(run), third(run);
            run();
            first.join();
            second.join();
            third.join();
            if (!ok || !sequence.ordered || sequence.last != 4000 ||
                source.revision() != 4000) {
                return false;
            }
        }
        return !token.active() && token.reset() == OK;
    }
}  // namespace

int main() {
    if (!commit_boundary() || !serial_delivery()) {
        return 1;
    }
    if (!cancel_during_delivery()) {
        return 2;
    }
    if (!delayed_first_writer()) {
        return 3;
    }
    return concurrent_delivery() ? 0 : 4;
}
