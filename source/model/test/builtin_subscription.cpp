// SPDX-License-Identifier: Apache-2.0

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <initializer_list>
#include <memory>
#include <new>
#include <thread>
#include <vector>
#include <view_ferry/item_model.hpp>
#include <view_ferry/value_model.hpp>

namespace {
    constexpr std::size_t LISTENER_COUNT = 128;
    constexpr std::size_t LISTENER_BYTES =
        LISTENER_COUNT *
        sizeof(std::shared_ptr<view_ferry::ModelSubscriptionState>);
    thread_local std::size_t fail_size = 0;
    thread_local std::size_t fail_nth = 0;
    thread_local std::size_t failed_allocations = 0;
}  // namespace

// Inject allocation failures only on the writer thread.
void* operator new(std::size_t size) {
    if ((fail_size && size == fail_size) || (fail_nth && --fail_nth == 0)) {
        ++failed_allocations;
        throw std::bad_alloc();
    }
    if (auto* memory = std::malloc(size ? size : 1)) {
        return memory;
    }
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept { std::free(memory); }

// Keep nothrow allocations on the same allocator when a sanitizer
// intercepts the standard library's nothrow overload separately.
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    try {
        return ::operator new(size);
    } catch (...) {
        return nullptr;
    }
}

void operator delete(void* memory, const std::nothrow_t&) noexcept {
    ::operator delete(memory);
}

#if defined(__cpp_sized_deallocation)
void operator delete(void* memory, std::size_t) noexcept {
    ::operator delete(memory);
}
#endif

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::exit(EXIT_FAILURE);                                      \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    ModelValue integer(int value) noexcept {
        ModelValue result;
        result.kind = ModelValueKind::INTEGER;
        result.integer_value = value;
        return result;
    }

    bool same_change(const ModelChange& a, const ModelChange& b) noexcept {
        return a.revision == b.revision && a.kind == b.kind &&
               a.index == b.index && a.count == b.count;
    }

    struct Recorder final : ModelObserver {
        ModelChange changes[2];
        std::size_t count = 0;

        void on_model_change(const ModelChange& change) noexcept override {
            VF_CHECK(count < 2);
            changes[count++] = change;
        }
    };

    template <typename Write>
    struct Reentrant final : ModelObserver {
        Reentrant(const Write& write, ModelChange& output,
                  ModelRevision expected) noexcept
            : write_(write), output_(output), expected_(expected) {}

        void on_model_change(const ModelChange& change) noexcept override {
            if (change.revision == expected_) {
                const auto before = change;
                VF_CHECK(write_(output_) == OK);
                VF_CHECK(output_.revision == expected_ + 1);
                VF_CHECK(same_change(before, change));
            }
        }

    private:
        const Write& write_;
        ModelChange& output_;
        ModelRevision expected_;
    };

    template <typename Model, typename Outer, typename Inner>
    void stable_notice(Model& model, const Outer& outer, const Inner& inner) {
        const auto previous = model.revision();
        ModelChange output;
        Reentrant<Inner> writer(inner, output, previous + 1);
        Recorder reader;
        ModelSubscription first, second;
        VF_CHECK(model.subscribe(writer, first) == OK);
        VF_CHECK(model.subscribe(reader, second) == OK);
        VF_CHECK(outer(output) == OK);

        std::vector<ModelChange> history;
        VF_CHECK(model.changes_since(previous, history) == OK);
        // Inline reentry delivers the inner write to the second observer
        // before the original notice reaches that observer.
        VF_CHECK(history.size() == 2 && reader.count == 2);
        VF_CHECK(same_change(history[1], reader.changes[0]));
        VF_CHECK(same_change(history[0], reader.changes[1]));
    }

    void stable_value_notice() {
        MutableValueModel model;
        stable_notice(
            model,
            [&](ModelChange& change) {
                return model.write(integer(1), change);
            },
            [&](ModelChange& change) {
                return model.write(integer(2), change);
            });
    }

    void stable_item_notices() {
        for (const auto kind :
             {ModelChangeKind::INSERT, ModelChangeKind::UPDATE,
              ModelChangeKind::REMOVE, ModelChangeKind::RESET}) {
            MutableItemModel model;
            ModelChange seed;
            VF_CHECK(model.insert(0, {}, seed) == OK);
            ModelItem row;
            row.enabled = false;
            const auto outer = [&](ModelChange& change) {
                switch (kind) {
                    case ModelChangeKind::INSERT:
                        return model.insert(1, row, change);
                    case ModelChangeKind::UPDATE:
                        return model.update(0, row, change);
                    case ModelChangeKind::REMOVE:
                        return model.remove(0, change);
                    default:
                        return model.clear(change);
                }
            };
            stable_notice(model, outer, [&](ModelChange& change) {
                return model.insert(0, {}, change);
            });
        }
    }

    template <typename Model>
    void token_outlives_model() {
        Recorder observer;
        ModelSubscription token;
        {
            Model model;
            VF_CHECK(model.subscribe(observer, token) == OK && token.active());
        }
        VF_CHECK(!token.active());
        VF_CHECK(token.reset() == OK && !token.active());
    }

    template <typename Model, typename Write>
    void prune_before_copy(Model& model, const Write& write) {
        Recorder observer;
        std::vector<ModelSubscription> tokens(LISTENER_COUNT);
        for (auto& token : tokens) {
            VF_CHECK(model.subscribe(observer, token) == OK);
        }

        ModelChange output;
        const auto attempt = [&] {
            failed_allocations = 0;
            fail_size = LISTENER_BYTES;
            const auto status = write(output);
            fail_size = 0;
            return status;
        };

        // Prove that the targeted allocation fault is armed on this build.
        output.revision = 99;
        VF_CHECK(attempt() == ErrorCode::OUT_OF_MEMORY);
        VF_CHECK(failed_allocations == 1 && model.revision() == 0 &&
                 output.revision == 99);
        for (auto& token : tokens) {
            VF_CHECK(token.reset() == OK);
        }
        VF_CHECK(attempt() == OK);
        VF_CHECK(failed_allocations == 0 && model.revision() == 1 &&
                 output.revision == 1 && observer.count == 0);
    }

    struct Gate final : ModelObserver {
        Gate() : released(release.get_future()) {}

        void on_model_change(const ModelChange&) noexcept override {
            entered.set_value();
            released.wait();
        }

        std::promise<void> entered;
        std::promise<void> release;
        std::future<void> released;
    };

    template <typename Model, typename Write>
    void cancel_after_capture(Model& model, const Write& write) {
        Gate gate;
        Recorder observer;
        ModelSubscription first, second;
        VF_CHECK(model.subscribe(gate, first) == OK);
        VF_CHECK(model.subscribe(observer, second) == OK);
        auto entered = gate.entered.get_future();
        std::thread worker([&] {
            ModelChange result;
            VF_CHECK(write(result) == OK);
        });
        VF_CHECK(entered.wait_for(std::chrono::seconds(5)) ==
                 std::future_status::ready);
        VF_CHECK(second.reset() == OK && !second.active());
        gate.release.set_value();
        worker.join();
        VF_CHECK(observer.count == 0);
    }

    template <typename Model>
    void history_suffix(const Model& model, ModelChangeKind expected) {
        std::vector<ModelChange> changes(1);
        changes.front().revision = 999;
        constexpr ModelRevision COUNT = 257;
        VF_CHECK(model.changes_since(COUNT + 1, changes) ==
                     ErrorCode::INVALID_ARGUMENT &&
                 changes.size() == 1 && changes.front().revision == 999);

        // A failed growth must leave the caller's last read intact.
        failed_allocations = 0;
        fail_nth = 1;
        const auto failed = model.changes_since(0, changes);
        fail_nth = 0;
        VF_CHECK(failed == ErrorCode::OUT_OF_MEMORY &&
                 failed_allocations == 1 && changes.size() == 1 &&
                 changes.front().revision == 999);
        VF_CHECK(model.changes_since(0, changes) == OK &&
                 changes.size() == COUNT);
        const auto* storage = changes.data();
        for (ModelRevision after :
             {COUNT - 1, COUNT - 32, COUNT / 2, COUNT, ModelRevision(0)}) {
            failed_allocations = 0;
            fail_nth = 1;
            const auto result = model.changes_since(after, changes);
            fail_nth = 0;
            VF_CHECK(result == OK && failed_allocations == 0 &&
                     changes.size() == COUNT - after);
            for (std::size_t i = 0; i < changes.size(); ++i) {
                const auto& entry = changes[i];
                VF_CHECK(changes.data() == storage &&
                         entry.revision == after + i + 1 &&
                         entry.kind == expected && entry.count == 1);
            }
        }
    }

    void check_histories() {
        MutableItemModel rows;
        MutableValueModel values;
        ModelChangeSource source;
        for (int i = 0; i < 257; ++i) {
            ModelChange change;
            VF_CHECK(rows.insert(i, {}, change) == OK);
            VF_CHECK(source.record(change) == OK);
            VF_CHECK(values.write(integer(i + 1), change) == OK);
        }
        history_suffix(rows, ModelChangeKind::INSERT);
        history_suffix(source, ModelChangeKind::INSERT);
        history_suffix(values, ModelChangeKind::VALUE);
    }

    void remove_allocation_failure() {
        MutableItemModel model;
        Recorder observer;
        ModelSubscription token;
        ModelItem first, second;
        first.key.assign(32, 'a');
        first.text.assign(64, 'b');
        second.key.assign(32, 'c');
        second.text.assign(64, 'd');
        second.enabled = false;
        ModelChange output;
        VF_CHECK(model.insert(0, first, output) == OK &&
                 model.insert(1, second, output) == OK &&
                 model.subscribe(observer, token) == OK);

        const auto previous = output;
        const auto attempt = [&](std::size_t allocation) {
            failed_allocations = 0;
            fail_nth = allocation;
            const auto status = model.remove_if_revision(0, 2, output);
            fail_nth = 0;
            return status;
        };

        // Exercise every allocation up to the first successful commit. Debug
        // iterators can add a proxy allocation to the listener snapshot.
        std::size_t allocation = 1;
        for (;; ++allocation) {
            VF_CHECK(allocation <= 16);
            const auto result = attempt(allocation);
            if (result == OK) break;
            VF_CHECK(result == ErrorCode::OUT_OF_MEMORY);
            VF_CHECK(failed_allocations == 1 && same_change(output, previous) &&
                     observer.count == 0);
            std::vector<ModelItem> rows;
            ModelRevision revision = 0;
            VF_CHECK(model.snapshot(rows, revision) == OK && revision == 2 &&
                     rows.size() == 2 && rows[0].key == first.key &&
                     rows[0].text == first.text && rows[0].enabled &&
                     rows[1].key == second.key && rows[1].text == second.text &&
                     !rows[1].enabled);
            std::vector<ModelChange> history;
            VF_CHECK(model.changes_since(0, history) == OK &&
                     history.size() == 2 &&
                     history[0].kind == ModelChangeKind::INSERT &&
                     same_change(history[1], previous));
        }
        // Both the listener buffer and history growth were exercised.
        VF_CHECK(allocation >= 3 && failed_allocations == 0 &&
                 observer.count == 1 && output.revision == 3 &&
                 output.kind == ModelChangeKind::REMOVE);
        ModelItem remaining;
        VF_CHECK(model.item(0, remaining) == OK &&
                 remaining.key == second.key && remaining.text == second.text &&
                 !remaining.enabled);
    }
}  // namespace

int main() {
    stable_value_notice();
    stable_item_notices();
    token_outlives_model<MutableValueModel>();
    token_outlives_model<MutableItemModel>();

    MutableValueModel values;
    prune_before_copy(values, [&](ModelChange& change) {
        return values.write(integer(1), change);
    });
    cancel_after_capture(values, [&](ModelChange& change) {
        return values.write(integer(2), change);
    });

    MutableItemModel items;
    prune_before_copy(items, [&](ModelChange& change) {
        return items.insert(0, {}, change);
    });
    cancel_after_capture(items, [&](ModelChange& change) {
        return items.insert(0, {}, change);
    });
    remove_allocation_failure();
    check_histories();
    return EXIT_SUCCESS;
}
