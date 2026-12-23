// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <view_ferry/binding.hpp>
#include <view_ferry/value_model.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;

    struct Target final : ValueBindingTarget {
        ErrorCode apply_value(const ModelValue& value,
                              ModelRevision revision) noexcept override {
            ++calls;
            last = value;
            last_revision = revision;
            return result;
        }

        int calls = 0;
        ModelValue last;
        ModelRevision last_revision = 0;
        ErrorCode result = ErrorCode::SUCCESS;
    };

    struct BlockingTarget final : ValueBindingTarget {
        ErrorCode apply_value(const ModelValue&, ModelRevision) noexcept override {
            entered.store(true, std::memory_order_release);
            while (!release.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }
            return ErrorCode::SUCCESS;
        }

        std::atomic<bool> entered{false};
        std::atomic<bool> release{false};
    };
}

int main() {
    using namespace view_ferry;
    ModelValue initial;
    initial.kind = ModelValueKind::TEXT;
    initial.text_value = "initial";
    MutableValueModel model(initial);
    Target target;
    ValueBinding binding;

    VF_CHECK(binding.bind(model, target) == ErrorCode::SUCCESS);
    VF_CHECK(binding.active() && target.calls == 1 &&
             target.last.text_value == "initial" && target.last_revision == 0);

    ModelValue next = initial;
    next.text_value = "next";
    ModelChange change;
    VF_CHECK(model.write(next, change) == ErrorCode::SUCCESS &&
             change.revision == 1 && target.calls == 2 &&
             target.last.text_value == "next" && target.last_revision == 1);

    target.result = ErrorCode::INVALID_STATE;
    next.text_value = "failed";
    VF_CHECK(model.write(next, change) == ErrorCode::SUCCESS &&
             binding.last_error() == ErrorCode::INVALID_STATE);
    VF_CHECK(binding.unbind() == ErrorCode::SUCCESS && !binding.active());
    const int calls = target.calls;
    next.text_value = "detached";
    VF_CHECK(model.write(next, change) == ErrorCode::SUCCESS &&
             target.calls == calls);

    MutableValueModel blocking_model(initial);
    BlockingTarget blocking_target;
    blocking_target.release.store(true, std::memory_order_release);
    ValueBinding blocking_binding;
    VF_CHECK(blocking_binding.bind(blocking_model, blocking_target) ==
             ErrorCode::SUCCESS);
    blocking_target.entered.store(false, std::memory_order_release);
    blocking_target.release.store(false, std::memory_order_release);
    next.text_value = "blocked";
    std::thread writer([&] { blocking_model.write(next, change); });
    for (int attempt = 0; attempt != 100 &&
                              !blocking_target.entered.load(std::memory_order_acquire);
         ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    VF_CHECK(blocking_target.entered.load(std::memory_order_acquire));
    std::atomic<bool> unbound{false};
    std::thread unbinder([&] {
        blocking_binding.unbind();
        unbound.store(true, std::memory_order_release);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    VF_CHECK(!unbound.load(std::memory_order_acquire));
    blocking_target.release.store(true, std::memory_order_release);
    unbinder.join();
    writer.join();
    VF_CHECK(unbound.load(std::memory_order_acquire) && !blocking_binding.active());
    return 0;
}
