// SPDX-License-Identifier: Apache-2.0

#include <condition_variable>
#include <mutex>
#include <new>
#include <thread>
#include <utility>
#include <view_ferry/binding.hpp>

namespace view_ferry {
    struct ValueBinding::Impl final : ModelObserver {
        mutable std::mutex mutex;
        std::condition_variable idle;
        ValueModel* model = nullptr;
        ValueBindingTarget* target = nullptr;
        ModelSubscription subscription;
        ModelRevision applied = 0;
        std::thread::id dispatcher;
        bool pending = false;
        bool stopping = false;
        bool active = false;
        ErrorCode error = ErrorCode::SUCCESS;

        void on_model_change(const ModelChange&) noexcept override;
        ErrorCode deliver(std::unique_lock<std::mutex>& lock) noexcept;
        ErrorCode stop() noexcept;
    };

    // Exactly one thread applies snapshots. Concurrent or reentrant writes
    // ask it to read again instead of blocking behind a target's UI request.
    ErrorCode ValueBinding::Impl::deliver(
        std::unique_lock<std::mutex>& lock) noexcept {
        while (active && pending) {
            pending = false;
            ModelValue value;
            ModelRevision revision = 0;
            auto* source = model;
            lock.unlock();
            const auto status = source->snapshot(value, revision);
            lock.lock();
            if (!active) {
                break;
            }
            if (status != ErrorCode::SUCCESS) {
                error = status;
                continue;
            }
            if (revision != 0 && revision <= applied) {
                continue;
            }
            auto* destination = target;
            lock.unlock();
            const auto result = destination->apply_value(value, revision);
            lock.lock();
            if (active) {
                error = result;
                if (result == ErrorCode::SUCCESS) {
                    applied = revision;
                }
            }
        }
        dispatcher = {};
        idle.notify_all();
        return error;
    }

    void ValueBinding::Impl::on_model_change(const ModelChange&) noexcept {
        std::unique_lock<std::mutex> lock(mutex);
        if (!active) {
            return;
        }
        pending = true;
        if (dispatcher == std::thread::id{}) {
            dispatcher = std::this_thread::get_id();
            deliver(lock);
        }
    }

    ErrorCode ValueBinding::Impl::stop() noexcept {
        std::unique_lock<std::mutex> lock(mutex);
        const bool self = dispatcher == std::this_thread::get_id();
        if (!active) {
            if (!self) {
                idle.wait(lock, [this] {
                    return !stopping && dispatcher == std::thread::id{};
                });
            }
            return ErrorCode::SUCCESS;
        }
        active = false;
        stopping = true;
        auto previous = std::move(subscription);
        model = nullptr;
        target = nullptr;
        lock.unlock();
        const auto result = previous.reset();
        lock.lock();
        if (!self) {
            idle.wait(lock, [this] { return dispatcher == std::thread::id{}; });
        }
        stopping = false;
        idle.notify_all();
        return result;
    }

    ValueBinding::ValueBinding() noexcept : impl_(new (std::nothrow) Impl) {}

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
        std::unique_lock<std::mutex> lock(impl_->mutex);
        if (impl_->active || impl_->stopping ||
            impl_->dispatcher != std::thread::id{}) {
            return ErrorCode::INVALID_STATE;
        }
        impl_->model = &model;
        impl_->target = &target;
        impl_->active = true;
        impl_->error = ErrorCode::SUCCESS;
        impl_->applied = 0;
        impl_->pending = true;
        impl_->dispatcher = std::this_thread::get_id();

        // Reserve dispatch before subscribing. Even a synchronous observer
        // notification during subscribe can only set pending.
        ModelSubscription next;
        lock.unlock();
        const auto result = model.subscribe(*impl_, next);
        lock.lock();
        if (!impl_->active || result != ErrorCode::SUCCESS) {
            impl_->active = false;
            impl_->target = nullptr;
            impl_->model = nullptr;
            impl_->error = result == ErrorCode::SUCCESS
                               ? ErrorCode::INVALID_STATE
                               : result;
            lock.unlock();
            next.reset();
            lock.lock();
        } else {
            impl_->subscription = std::move(next);
        }
        const auto initial = impl_->deliver(lock);
        if (initial != ErrorCode::SUCCESS && impl_->active) {
            impl_->active = false;
            impl_->stopping = true;
            impl_->model = nullptr;
            impl_->target = nullptr;
            auto failed = std::move(impl_->subscription);
            lock.unlock();
            failed.reset();
            lock.lock();
            impl_->stopping = false;
            impl_->idle.notify_all();
        }
        return initial;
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
