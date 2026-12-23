// SPDX-License-Identifier: Apache-2.0

#include <utility>
#include <view_ferry/model.hpp>
#include "model_impl.hpp"

namespace view_ferry {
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

    ErrorCode ModelSubscription::reset() noexcept {
        if (!state_) {
            return ErrorCode::SUCCESS;
        }
        state_->active.store(false, std::memory_order_release);
        state_.reset();
        return ErrorCode::SUCCESS;
    }

    bool ModelSubscription::active() const noexcept {
        return state_ && state_->active.load(std::memory_order_acquire);
    }
}  // namespace view_ferry
