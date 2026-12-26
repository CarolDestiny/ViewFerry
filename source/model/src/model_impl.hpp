// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_MODEL_IMPL_HPP_
#define VIEW_FERRY_MODEL_IMPL_HPP_

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <limits>
#include <memory>
#include <mutex>
#include <vector>
#include <view_ferry/model.hpp>

namespace view_ferry {
    struct ModelSubscriptionState {
        explicit ModelSubscriptionState(ModelObserver* observer_value) noexcept
            : observer(observer_value) {}

        std::atomic<bool> active{true};
        ModelObserver* const observer;
        std::mutex mutex;
        std::condition_variable idle;
        std::size_t in_flight = 0;

        void notify(const ModelChange& change) noexcept;
        void cancel() noexcept;
    };

    inline bool model_next_revision(ModelRevision current,
                                    ModelRevision& result) noexcept {
        if (current == (std::numeric_limits<ModelRevision>::max)()) {
            return false;
        }
        result = current + 1;
        return true;
    }

    using ModelListeners = std::vector<std::shared_ptr<ModelSubscriptionState>>;

    // Cancellation can wait. Call only outside the model lock.
    inline void model_cancel_listeners(
        const ModelListeners& listeners) noexcept {
        for (const auto& listener : listeners) {
            listener->cancel();
        }
    }

    inline void model_prune(ModelListeners& listeners) noexcept {
        listeners.erase(
            std::remove_if(
                listeners.begin(), listeners.end(),
                [](const std::shared_ptr<ModelSubscriptionState>& state) {
                    return !state->active.load();
                }),
            listeners.end());
    }

    inline void model_notify(const ModelListeners& listeners,
                             const ModelChange& change) noexcept {
        for (const auto& listener : listeners) {
            listener->notify(change);
        }
    }
}  // namespace view_ferry

#endif  // VIEW_FERRY_MODEL_IMPL_HPP_
