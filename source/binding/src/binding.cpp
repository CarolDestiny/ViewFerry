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
            bool stopping = false;
            bool active = false;
            ErrorCode error = ErrorCode::SUCCESS;

            void on_model_change(const ModelChange&) noexcept override;
            ErrorCode deliver(std::unique_lock<std::mutex>& lock) noexcept;
            ErrorCode start(Model& source, Target& destination) noexcept;
            ErrorCode stop() noexcept;
        };

        // Exactly one thread applies snapshots. Concurrent or reentrant writes
        // ask it to read again instead of blocking behind a target's UI
        // request.
        template <class Model, class Target, class Data>
        ErrorCode SnapshotBinding<Model, Target, Data>::deliver(
            std::unique_lock<std::mutex>& lock) noexcept {
            while (active && pending) {
                pending = false;
                Data value;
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
                const auto result = apply(*destination, value, revision);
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

        template <class Model, class Target, class Data>
        void SnapshotBinding<Model, Target, Data>::on_model_change(
            const ModelChange&) noexcept {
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

        template <class Model, class Target, class Data>
        ErrorCode SnapshotBinding<Model, Target, Data>::stop() noexcept {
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
                idle.wait(lock,
                          [this] { return dispatcher == std::thread::id{}; });
            }
            stopping = false;
            idle.notify_all();
            return result;
        }

        template <class Model, class Target, class Data>
        ErrorCode SnapshotBinding<Model, Target, Data>::start(
            Model& source, Target& destination) noexcept {
            std::unique_lock<std::mutex> lock(mutex);
            if (active || stopping || dispatcher != std::thread::id{}) {
                return ErrorCode::INVALID_STATE;
            }
            model = &source;
            target = &destination;
            active = true;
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
            if (!active || result != ErrorCode::SUCCESS) {
                active = false;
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
            const auto initial = deliver(lock);
            // Cancellation during the first snapshot or apply cannot establish
            // a link.
            if (!active) {
                if (initial == ErrorCode::SUCCESS) {
                    error = ErrorCode::INVALID_STATE;
                }
                return error;
            }
            if (initial != ErrorCode::SUCCESS) {
                active = false;
                stopping = true;
                model = nullptr;
                target = nullptr;
                auto failed = std::move(subscription);
                lock.unlock();
                failed.reset();
                lock.lock();
                stopping = false;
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

    ErrorCode ItemBinding::unbind() noexcept {
        return impl_ ? impl_->stop() : ErrorCode::OUT_OF_MEMORY;
    }

    bool ItemBinding::active() const noexcept {
        if (!impl_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->active;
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
