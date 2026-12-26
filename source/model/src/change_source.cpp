// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <memory>
#include <mutex>
#include <new>
#include <utility>
#include <vector>
#include <view_ferry/model.hpp>

#include "model_impl.hpp"

namespace view_ferry {
    struct ModelChangeSource::Impl {
        struct Listener {
            ModelRevision after;
            std::shared_ptr<ModelSubscriptionState> state;
        };
        using Listeners = std::vector<Listener>;

        std::mutex mutex;
        std::vector<ModelChange> history;
        std::shared_ptr<Listeners> listeners;
        ModelRevision ready = 0;
        ModelRevision delivered = 0;
        bool dispatching = false;
    };

    ModelChangeSource::ModelChangeSource() noexcept
        : impl_(new (std::nothrow) Impl) {}

    ModelChangeSource::~ModelChangeSource() noexcept {
        if (impl_ && impl_->listeners) {
            for (const auto& listener : *impl_->listeners) {
                listener.state->cancel();
            }
        }
        delete impl_;
    }

    ErrorCode ModelChangeSource::subscribe(
        ModelObserver& observer, ModelSubscription& subscription) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        // Cancelling the old token may wait for a reader of this source.
        subscription.reset();
        try {
            auto state = std::make_shared<ModelSubscriptionState>(&observer);
            auto next = std::make_shared<Impl::Listeners>();
            std::lock_guard<std::mutex> lock(impl_->mutex);
            // Snapshot on subscription so dispatch cannot fail after commit.
            if (impl_->listeners) {
                next->reserve(impl_->listeners->size() + 1);
                for (const auto& listener : *impl_->listeners) {
                    if (listener.state->active.load()) {
                        next->push_back(listener);
                    }
                }
            }
            next->push_back({impl_->history.size(), state});
            subscription.install(std::move(state));
            impl_->listeners = std::move(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode ModelChangeSource::record(ModelChange& change) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        switch (change.kind) {
            case ModelChangeKind::VALUE:
            case ModelChangeKind::INSERT:
            case ModelChangeKind::REMOVE:
            case ModelChangeKind::UPDATE:
                if (change.count == 0) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                break;
            case ModelChangeKind::RESET:
                break;
            default:
                return ErrorCode::INVALID_ARGUMENT;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        auto next = change;
        if (!model_next_revision(impl_->history.size(), next.revision)) {
            return ErrorCode::MODEL_REVISION_EXHAUSTED;
        }
        try {
            impl_->history.push_back(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        change = next;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ModelChangeSource::notify_through(
        ModelRevision revision) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::unique_lock<std::mutex> lock(impl_->mutex);
        if (revision > impl_->history.size()) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (revision <= impl_->ready) {
            return ErrorCode::SUCCESS;
        }
        // A later writer may arrive first. Only the explicitly unlocked
        // prefix is ready, even when history has already grown past it.
        impl_->ready = revision;
        if (impl_->dispatching) {
            return ErrorCode::SUCCESS;
        }
        impl_->dispatching = true;
        while (impl_->delivered < impl_->ready) {
            const auto listeners = impl_->listeners;
            if (!listeners) {
                impl_->delivered = impl_->ready;
                break;
            }
            const auto change =
                impl_->history[static_cast<std::size_t>(impl_->delivered)];
            ++impl_->delivered;
            lock.unlock();
            bool cancelled = false;
            for (const auto& listener : *listeners) {
                if (!listener.state->active.load()) {
                    cancelled = true;
                } else if (change.revision > listener.after) {
                    listener.state->notify(change);
                }
            }
            lock.lock();
            // Only this dispatcher visits a snapshot outside the lock.
            // A concurrent subscribe already pruned the replacement list.
            if (cancelled && listeners == impl_->listeners) {
                listeners->erase(
                    std::remove_if(listeners->begin(), listeners->end(),
                                   [](const Impl::Listener& entry) {
                                       return !entry.state->active.load();
                                   }),
                    listeners->end());
                if (listeners->empty()) {
                    impl_->listeners.reset();
                }
            }
        }
        impl_->dispatching = false;
        return ErrorCode::SUCCESS;
    }

    ModelRevision ModelChangeSource::revision() const noexcept {
        if (!impl_) {
            return 0;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->history.size();
    }

    ErrorCode ModelChangeSource::changes_since(
        ModelRevision after, std::vector<ModelChange>& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        const auto& history = impl_->history;
        if (after > history.size()) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        try {
            std::vector<ModelChange> copy(
                history.begin() + static_cast<std::size_t>(after),
                history.end());
            result.swap(copy);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
