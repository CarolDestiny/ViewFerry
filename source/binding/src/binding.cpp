// SPDX-License-Identifier: Apache-2.0

#include <condition_variable>
#include <mutex>
#include <new>
#include <thread>
#include <utility>
#include <view_ferry/binding.hpp>
#include <view_ferry/item_binding.hpp>

namespace view_ferry {
    namespace binding_detail {
        ErrorCode apply(ValueBindingTarget& target, const ModelValue& value,
                        ModelRevision revision) noexcept {
            return target.apply_value(value, revision);
        }

        ErrorCode apply(ItemBindingTarget& target,
                        const std::vector<ModelItem>& items,
                        ModelRevision revision) noexcept {
            return target.apply_items(items, revision);
        }

        template <class Model, class Target, class Data>
        struct SnapshotBinding : ModelObserver {
            mutable std::mutex mutex;
            std::condition_variable idle;
            Model* model = nullptr;
            Target* target = nullptr;
            ModelSubscription subscription;
            ModelRevision applied = 0;
            std::thread::id dispatcher;
            bool pending = false;
            enum class Phase { IDLE, ACTIVE, STOP_REQUESTED, STOPPING };
            Phase phase = Phase::IDLE;
            ErrorCode error = ErrorCode::SUCCESS;

            void on_model_change(const ModelChange&) noexcept override;
            void deliver(std::unique_lock<std::mutex>& lock) noexcept;
            ErrorCode start(Model& source, Target& destination) noexcept;
            ErrorCode request_stop() noexcept;
            ErrorCode stop() noexcept;
            bool accepting() const noexcept { return phase == Phase::ACTIVE; }
        };

        // Exactly one thread applies snapshots. Concurrent or reentrant writes
        // ask it to read again instead of blocking behind a target's UI
        // request.
        template <class Model, class Target, class Data>
        void SnapshotBinding<Model, Target, Data>::deliver(
            std::unique_lock<std::mutex>& lock) noexcept {
            while (accepting() && pending) {
                pending = false;
                Data value;
                ModelRevision revision = 0;
                auto* source = model;
                lock.unlock();
                const auto status = source->snapshot(value, revision);
                lock.lock();
                if (!accepting()) {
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
                const auto result = apply(*destination, value, revision);
                lock.lock();
                if (accepting()) {
                    error = result;
                    if (result == ErrorCode::SUCCESS) {
                        applied = revision;
                    }
                }
            }
            dispatcher = {};
            idle.notify_all();
        }

        template <class Model, class Target, class Data>
        void SnapshotBinding<Model, Target, Data>::on_model_change(
            const ModelChange&) noexcept {
            std::unique_lock<std::mutex> lock(mutex);
            if (!accepting()) {
                return;
            }
            pending = true;
            if (dispatcher == std::thread::id{}) {
                dispatcher = std::this_thread::get_id();
                deliver(lock);
            }
        }

        template <class Model, class Target, class Data>
        ErrorCode
        SnapshotBinding<Model, Target, Data>::request_stop() noexcept {
            // The dispatcher may be inside a synchronous window request.
            // Keep the subscription alive until stop() can drain it.
            std::lock_guard<std::mutex> lock(mutex);
            if (accepting()) {
                phase = Phase::STOP_REQUESTED;
                pending = false;
            }
            return ErrorCode::SUCCESS;
        }

        template <class Model, class Target, class Data>
        ErrorCode SnapshotBinding<Model, Target, Data>::stop() noexcept {
            std::unique_lock<std::mutex> lock(mutex);
            const bool self = dispatcher == std::this_thread::get_id();
            if (phase == Phase::IDLE || phase == Phase::STOPPING) {
                if (!self) {
                    idle.wait(lock, [this] {
                        return phase != Phase::STOPPING &&
                               dispatcher == std::thread::id{};
                    });
                }
                return ErrorCode::SUCCESS;
            }
            phase = Phase::STOPPING;
            auto previous = std::move(subscription);
            model = nullptr;
            target = nullptr;
            lock.unlock();
            const auto result = previous.reset();
            lock.lock();
            if (!self) {
                idle.wait(lock,
                          [this] { return dispatcher == std::thread::id{}; });
            }
            phase = Phase::IDLE;
            idle.notify_all();
            return result;
        }

        template <class Model, class Target, class Data>
        ErrorCode SnapshotBinding<Model, Target, Data>::start(
            Model& source, Target& destination) noexcept {
            std::unique_lock<std::mutex> lock(mutex);
            if (phase != Phase::IDLE || dispatcher != std::thread::id{}) {
                return ErrorCode::INVALID_STATE;
            }
            model = &source;
            target = &destination;
            phase = Phase::ACTIVE;
            error = ErrorCode::SUCCESS;
            applied = 0;
            pending = true;
            dispatcher = std::this_thread::get_id();

            // Reserve dispatch before subscribing. Even a synchronous observer
            // notification during subscribe can only set pending.
            ModelSubscription next;
            lock.unlock();
            const auto result = source.subscribe(*this, next);
            lock.lock();
            if (!accepting() || result != ErrorCode::SUCCESS) {
                if (phase != Phase::STOPPING) {
                    phase = Phase::IDLE;
                }
                target = nullptr;
                model = nullptr;
                error = result == ErrorCode::SUCCESS ? ErrorCode::INVALID_STATE
                                                     : result;
                lock.unlock();
                next.reset();
                lock.lock();
            } else {
                subscription = std::move(next);
            }
            deliver(lock);
            // On cancellation the caller never acquires a live binding.
            // A concurrent synchronous stop already owns its subscription.
            if (!accepting() && error == ErrorCode::SUCCESS) {
                error = ErrorCode::INVALID_STATE;
            }
            const auto initial = error;
            if (phase == Phase::STOP_REQUESTED ||
                (accepting() && initial != ErrorCode::SUCCESS)) {
                phase = Phase::STOPPING;
                model = nullptr;
                target = nullptr;
                auto failed = std::move(subscription);
                lock.unlock();
                failed.reset();
                lock.lock();
                phase = Phase::IDLE;
                idle.notify_all();
            }
            return initial;
        }

    }  // namespace binding_detail

    struct ValueBinding::Impl final
        : binding_detail::SnapshotBinding<ValueModel, ValueBindingTarget,
                                          ModelValue> {};
    struct ItemBinding::Impl final
        : binding_detail::SnapshotBinding<ItemModel, ItemBindingTarget,
                                          std::vector<ModelItem>> {};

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
        return impl_->start(model, target);
    }

    ErrorCode ValueBinding::request_unbind() noexcept {
        return impl_ ? impl_->request_stop() : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode ValueBinding::unbind() noexcept {
        return impl_ ? impl_->stop() : ErrorCode::OUT_OF_MEMORY;
    }

    bool ValueBinding::active() const noexcept {
        if (!impl_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->accepting();
    }

    ErrorCode ValueBinding::last_error() const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->error;
    }

    ModelRevision ValueBinding::applied_revision() const noexcept {
        if (!impl_) {
            return 0;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->applied;
    }

    ItemBinding::ItemBinding() noexcept : impl_(new (std::nothrow) Impl) {}

    ItemBinding::~ItemBinding() noexcept {
        if (impl_) {
            impl_->stop();
            delete impl_;
        }
    }

    ErrorCode ItemBinding::bind(ItemModel& model,
                                ItemBindingTarget& target) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return impl_->start(model, target);
    }

    ErrorCode ItemBinding::request_unbind() noexcept {
        return impl_ ? impl_->request_stop() : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode ItemBinding::unbind() noexcept {
        return impl_ ? impl_->stop() : ErrorCode::OUT_OF_MEMORY;
    }

    bool ItemBinding::active() const noexcept {
        if (!impl_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->accepting();
    }

    ErrorCode ItemBinding::last_error() const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->error;
    }

    ModelRevision ItemBinding::applied_revision() const noexcept {
        if (!impl_) {
            return 0;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->applied;
    }
}  // namespace view_ferry
