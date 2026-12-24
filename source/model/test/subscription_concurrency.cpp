// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <chrono>
#include <future>
#include <thread>
#include <view_ferry/value_model.hpp>

namespace {
    using namespace view_ferry;

    struct Nested final : ModelObserver {
        MutableValueModel model;
        ModelSubscription token;
        int calls = 0;

        void on_model_change(const ModelChange&) noexcept override {
            if (++calls == 1) {
                ModelChange change;
                ModelValue next;
                next.kind = ModelValueKind::BOOLEAN;
                model.write(next, change);
            } else {
                token.reset();
            }
        }
    };

    struct Paused final : ModelObserver {
        std::promise<void> entered;
        std::promise<void> resume;
        void on_model_change(const ModelChange&) noexcept override {
            entered.set_value();
            resume.get_future().wait();
        }
    };

    class Observer final : public view_ferry::ModelObserver {
    public:
        void on_model_change(const view_ferry::ModelChange&) noexcept override {
            callbacks.fetch_add(1, std::memory_order_relaxed);
        }

        std::atomic<unsigned int> callbacks{0};
    };
}  // namespace

int main() {
    using namespace view_ferry;

    MutableValueModel model;
    Observer observer;
    ModelSubscription subscription;
    if (model.subscribe(observer, subscription) != ErrorCode::SUCCESS ||
        !subscription.active()) {
        return 1;
    }

    std::atomic<bool> started{false};
    std::thread writer([&model, &started]() {
        started.store(true, std::memory_order_release);
        for (std::int64_t index = 0; index < 256; ++index) {
            ModelValue value;
            value.kind = ModelValueKind::INTEGER;
            value.integer_value = index;
            ModelChange change;
            if (model.write(value, change) != ErrorCode::SUCCESS) {
                return;
            }
        }
    });

    while (!started.load(std::memory_order_acquire)) {
        std::this_thread::yield();
    }
    subscription.reset();
    if (subscription.active()) {
        writer.join();
        return 2;
    }
    writer.join();

    const unsigned int callbacks_after_reset = observer.callbacks.load();
    ModelValue final_value;
    final_value.kind = ModelValueKind::INTEGER;
    final_value.integer_value = 1000;
    ModelChange final_change;
    if (model.write(final_value, final_change) != ErrorCode::SUCCESS ||
        observer.callbacks.load() != callbacks_after_reset) {
        return 3;
    }
    Nested nested;
    if (nested.model.subscribe(nested, nested.token) != ErrorCode::SUCCESS ||
        nested.model.write(final_value, final_change) != ErrorCode::SUCCESS ||
        nested.calls != 2 || nested.token.active()) {
        return 4;
    }

    Paused paused;
    if (model.subscribe(paused, subscription) != ErrorCode::SUCCESS) {
        return 5;
    }
    std::thread blocked([&] {
        ModelValue value;
        ModelChange change;
        model.write(value, change);
    });
    paused.entered.get_future().wait();
    std::promise<void> cancelling;
    auto reset = std::async(std::launch::async, [&] {
        cancelling.set_value();
        return subscription.reset();
    });
    cancelling.get_future().wait();
    const auto status = reset.wait_for(std::chrono::milliseconds(25));
    paused.resume.set_value();
    blocked.join();
    if (status != std::future_status::timeout ||
        reset.get() != ErrorCode::SUCCESS) {
        return 6;
    }

    MutableValueModel snapshots;
    std::atomic<bool> valid{true};
    std::atomic<bool> complete{false};
    std::thread updater([&] {
        for (std::int64_t i = 1; i <= 4096; ++i) {
            ModelValue value;
            ModelChange change;
            value.kind = ModelValueKind::INTEGER;
            value.integer_value = i;
            if (snapshots.write(value, change) != ErrorCode::SUCCESS) {
                valid = false;
            }
        }
        complete = true;
    });
    do {
        ModelValue value;
        ModelRevision version = 0;
        if (snapshots.snapshot(value, version) != ErrorCode::SUCCESS ||
            static_cast<ModelRevision>(value.integer_value) != version) {
            valid = false;
        }
    } while (!complete.load());
    updater.join();
    return valid && snapshots.revision() == 4096 ? 0 : 7;
}
