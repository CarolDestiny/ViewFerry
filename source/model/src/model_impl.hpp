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

    // History is contiguous, retained from revision one. An exclusive
    // revision cursor is already the zero-based offset of the next change.
    inline ErrorCode model_changes_since(
        const std::vector<ModelChange>& history, ModelRevision after,
        std::vector<ModelChange>& result) noexcept {
        if (after > history.size()) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const auto offset = static_cast<std::size_t>(after);
        const auto count = history.size() - offset;
        if (!count) {
            result.clear();
            return ErrorCode::SUCCESS;
        }
        try {
            const auto first = history.begin() + offset;
            if (count > result.capacity()) {
                // Allocate before replacing the caller's last successful read.
                std::vector<ModelChange> copy(first, history.end());
                result.swap(copy);
            } else {
                result.assign(first, history.end());
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    // Enter with the model locked. A mutation must preserve the old data on
    // failure. Only a successful commit releases the lock and calls listeners.
    template <typename Model, typename Mutation>
    ErrorCode model_commit(std::unique_lock<std::mutex>& lock, Model& state,
                           ModelChange next, ModelChange& change,
                           const Mutation& mutate) noexcept {
        if (!model_next_revision(state.revision, next.revision)) {
            return ErrorCode::MODEL_REVISION_EXHAUSTED;
        }
        const auto before = state.history.size();
        try {
            model_prune(state.listeners);
            // A default-constructed vector can allocate its iterator proxy
            // inside a noexcept constructor on debug builds of the MSVC STL.
            const ModelListeners observers(state.listeners);
            state.history.push_back(next);
            mutate();
            state.revision = next.revision;
            change = next;
            lock.unlock();
            // A callback can write again using the caller's change object.
            model_notify(observers, next);
        } catch (...) {
            if (state.history.size() != before) {
                state.history.pop_back();
            }
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry

#endif  // VIEW_FERRY_MODEL_IMPL_HPP_
