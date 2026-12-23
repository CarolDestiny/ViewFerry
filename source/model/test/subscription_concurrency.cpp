// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <thread>
#include <view_ferry/value_model.hpp>

namespace {
    class Observer final : public view_ferry::ModelObserver {
    public:
        void on_model_change(
            const view_ferry::ModelChange&) noexcept override {
            callbacks.fetch_add(1, std::memory_order_relaxed);
        }

        std::atomic<unsigned int> callbacks{0};
    };
}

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
    return 0;
}
