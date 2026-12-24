// SPDX-License-Identifier: Apache-2.0

#include <utility>
#include <view_ferry/model.hpp>

#include "model_impl.hpp"

namespace view_ferry {
    namespace {
        // Self-cancellation, including nested notifications on this thread,
        // must not wait for the current callback to return.
        struct Delivery {
            ModelSubscriptionState* state;
            Delivery* previous;
        };
        thread_local Delivery* current = nullptr;
    }  // namespace

    void ModelSubscriptionState::notify(const ModelChange& change) noexcept {
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (!active.load()) {
                return;
            }
            ++in_flight;
        }
        Delivery call{this, current};
        current = &call;
        observer->on_model_change(change);
        current = call.previous;
        std::lock_guard<std::mutex> lock(mutex);
        --in_flight;
        if (!active.load()) {
            idle.notify_all();
        }
    }

    void ModelSubscriptionState::cancel() noexcept {
        std::size_t own = 0;
        for (auto* call = current; call; call = call->previous) {
            if (call->state == this) {
                ++own;
            }
        }
        std::unique_lock<std::mutex> lock(mutex);
        active.store(false);
        idle.wait(lock, [this, own] { return in_flight <= own; });
    }

    ModelSubscription::~ModelSubscription() noexcept { reset(); }

    ModelSubscription::ModelSubscription(ModelSubscription&& other) noexcept
        : state_(std::move(other.state_)) {}

    ModelSubscription& ModelSubscription::operator=(
        ModelSubscription&& other) noexcept {
        if (this != &other) {
            reset();
            state_ = std::move(other.state_);
        }
        return *this;
    }

    void ModelSubscription::install(
        std::shared_ptr<ModelSubscriptionState> state) noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        state_ = std::move(state);
    }

    ErrorCode ModelSubscription::reset() noexcept {
        std::shared_ptr<ModelSubscriptionState> state;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            state.swap(state_);
        }
        if (state) {
            state->cancel();
        }
        return ErrorCode::SUCCESS;
    }

    bool ModelSubscription::active() const noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        return state_ && state_->active.load(std::memory_order_acquire);
    }
}  // namespace view_ferry
