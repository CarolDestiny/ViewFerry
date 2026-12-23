// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_MODEL_IMPL_HPP_
#define VIEW_FERRY_MODEL_IMPL_HPP_

#include <atomic>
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
        ModelObserver* observer;
    };

    inline bool model_next_revision(ModelRevision current,
                                    ModelRevision& result) noexcept {
        if (current == (std::numeric_limits<ModelRevision>::max)()) {
            return false;
        }
        result = current + 1;
        return true;
    }

    inline void model_notify(
        const std::vector<std::shared_ptr<ModelSubscriptionState>>& listeners,
        const ModelChange& change) noexcept {
        for (const auto& listener : listeners) {
            if (listener && listener->active.load(std::memory_order_acquire) &&
                listener->observer) {
                listener->observer->on_model_change(change);
            }
        }
    }
}  // namespace view_ferry

#endif  // VIEW_FERRY_MODEL_IMPL_HPP_
