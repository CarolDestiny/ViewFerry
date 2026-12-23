// SPDX-License-Identifier: Apache-2.0

#include <condition_variable>
#include <mutex>
#include <new>
#include <thread>

#include <view_ferry/binding.hpp>

namespace view_ferry {
    struct ValueBinding::Impl final : ModelObserver {
        explicit Impl(ValueBinding& owner) noexcept : owner(owner) {}

        ValueBinding& owner;
        mutable std::mutex mutex;
        std::mutex dispatch_mutex;
        std::condition_variable callbacks_done;
        ValueModel* model = nullptr;
        ValueBindingTarget* target = nullptr;
        ModelSubscription subscription;
        ModelRevision generation = 0;
        ModelRevision last_queued_revision = 0;
        ModelRevision last_applied_revision = 0;
        std::size_t callbacks = 0;
        bool active = false;
        ErrorCode error = ErrorCode::SUCCESS;

        void on_model_change(const ModelChange& change) noexcept override;
        ErrorCode apply_snapshot(const ModelValue& value,
                                 ModelRevision revision,
                                 ModelRevision expected_generation) noexcept;
        ErrorCode stop() noexcept;
        void fail(ErrorCode value, ModelRevision expected_generation) noexcept;
    };

    namespace {
        thread_local void* callback_binding = nullptr;
    }

    void ValueBinding::Impl::fail(
        ErrorCode value, ModelRevision expected_generation) noexcept {
        std::lock_guard<std::mutex> lock(mutex);
        if (active && generation == expected_generation) {
            error = value;
        }
    }

    ErrorCode ValueBinding::Impl::apply_snapshot(
        const ModelValue& value, ModelRevision revision,
        ModelRevision expected_generation) noexcept {
        std::unique_lock<std::mutex> dispatch_lock(dispatch_mutex);
        ValueBindingTarget* current_target = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (!active || generation != expected_generation) {
                return ErrorCode::SUCCESS;
            }
            if (revision != 0 && revision <= last_queued_revision) {
                return ErrorCode::SUCCESS;
            }
            if (revision != 0) {
                last_queued_revision = revision;
            }
            current_target = target;
        }
        if (!current_target) {
            return ErrorCode::INVALID_STATE;
        }
        const auto result = current_target->apply_value(value, revision);
        std::lock_guard<std::mutex> lock(mutex);
        if (!active || generation != expected_generation) {
            return ErrorCode::SUCCESS;
        }
        if (result == ErrorCode::SUCCESS) {
            if (revision != 0) {
                last_applied_revision = revision;
            }
            error = ErrorCode::SUCCESS;
        } else {
            error = result;
        }
        return result;
    }

    void ValueBinding::Impl::on_model_change(const ModelChange& change) noexcept {
        ValueModel* current_model = nullptr;
        ModelRevision current_generation = 0;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (!active || !model) {
                return;
            }
            ++callbacks;
            current_model = model;
            current_generation = generation;
        }

        auto* previous_binding = callback_binding;
        callback_binding = this;
        ModelValue value;
        const auto read_result = current_model->read(value);
        if (read_result == ErrorCode::SUCCESS) {
            const auto current_revision = current_model->revision();
            if (change.revision == 0 || current_revision == 0 ||
                change.revision <= current_revision) {
                apply_snapshot(value, current_revision, current_generation);
            }
        } else {
            fail(read_result, current_generation);
        }
        callback_binding = previous_binding;
        {
            std::lock_guard<std::mutex> lock(mutex);
            --callbacks;
        }
        callbacks_done.notify_all();
    }

    ErrorCode ValueBinding::Impl::stop() noexcept {
        ModelSubscription old_subscription;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (!active) {
                return ErrorCode::SUCCESS;
            }
            active = false;
            ++generation;
            old_subscription = std::move(subscription);
            model = nullptr;
            target = nullptr;
        }
        const auto reset_result = old_subscription.reset();
        std::unique_lock<std::mutex> lock(mutex);
        const std::size_t remaining = callback_binding == this ? 1 : 0;
        callbacks_done.wait(lock, [this, remaining] { return callbacks <= remaining; });
        return reset_result;
    }

    ValueBinding::ValueBinding() noexcept : impl_(new (std::nothrow) Impl(*this)) {}

    ValueBinding::~ValueBinding() noexcept {
        if (impl_) {
            impl_->stop();
            delete impl_;
        }
    }

    ErrorCode ValueBinding::bind(ValueModel& model,
                                 ValueBindingTarget& target) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            if (impl_->active) {
                return ErrorCode::INVALID_STATE;
            }
            ++impl_->generation;
            impl_->model = &model;
            impl_->target = &target;
            impl_->active = true;
            impl_->error = ErrorCode::SUCCESS;
            impl_->last_queued_revision = 0;
            impl_->last_applied_revision = 0;
        }

        ModelValue first;
        auto result = model.read(first);
        if (result != ErrorCode::SUCCESS) {
            impl_->stop();
            return result;
        }
        const auto first_revision = model.revision();
        result = model.subscribe(*impl_, impl_->subscription);
        if (result != ErrorCode::SUCCESS) {
            impl_->stop();
            return result;
        }
        ModelValue second;
        result = model.read(second);
        if (result != ErrorCode::SUCCESS) {
            impl_->stop();
            return result;
        }
        const auto second_revision = model.revision();
        const auto generation = [&] {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            return impl_->generation;
        }();
        (void)first;
        (void)first_revision;
        return impl_->apply_snapshot(second, second_revision, generation);
    }

    ErrorCode ValueBinding::unbind() noexcept {
        return impl_ ? impl_->stop() : ErrorCode::OUT_OF_MEMORY;
    }

    bool ValueBinding::active() const noexcept {
        if (!impl_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->active;
    }

    ErrorCode ValueBinding::last_error() const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->error;
    }
}  // namespace view_ferry
