// SPDX-License-Identifier: Apache-2.0

#include <mutex>
#include <new>
#include <utility>
#include <vector>
#include <view_ferry/item_model.hpp>

#include "model_impl.hpp"

namespace view_ferry {
    struct MutableItemModel::Impl {
        std::vector<ModelItem> items;
        ModelRevision revision = 0;
        std::vector<ModelChange> history;
        ModelListeners listeners;
        mutable std::mutex mutex;

        ErrorCode update(std::size_t index, const ModelItem& item_value,
                         const ModelRevision* expected,
                         ModelChange& change) noexcept;
        ErrorCode remove(std::size_t index, const ModelRevision* expected,
                         ModelChange& change) noexcept;
    };

    MutableItemModel::MutableItemModel() noexcept
        : impl_(new (std::nothrow) Impl) {}

    MutableItemModel::~MutableItemModel() noexcept {
        if (impl_) {
            model_cancel_listeners(impl_->listeners);
        }
        delete impl_;
    }

    ErrorCode ItemModel::snapshot(std::vector<ModelItem>& items,
                                  ModelRevision& version) const noexcept {
        // Compatibility path for custom models with per-row reads.
        std::vector<ModelItem> result;
        constexpr int MAX_ATTEMPTS = 4;
        try {
            for (int attempt = 0; attempt < MAX_ATTEMPTS; ++attempt) {
                const auto before = this->revision();
                std::size_t count = 0;
                auto status = this->item_count(count);
                if (status != ErrorCode::SUCCESS) {
                    return status;
                }
                result.clear();
                result.reserve(count);
                for (std::size_t index = 0; index < count; ++index) {
                    ModelItem item;
                    status = this->item(index, item);
                    if (status != ErrorCode::SUCCESS) {
                        break;
                    }
                    result.push_back(std::move(item));
                }
                const auto after = this->revision();
                if (status != ErrorCode::SUCCESS &&
                    status != ErrorCode::MODEL_INDEX_OUT_OF_RANGE) {
                    return status;
                }
                if (before == after) {
                    if (status == ErrorCode::SUCCESS) {
                        items.swap(result);
                        version = after;
                    }
                    return status;
                }
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        // Keep the prior snapshot when writers prevent a consistent read.
        return ErrorCode::INVALID_STATE;
    }

    ErrorCode MutableItemModel::snapshot(
        std::vector<ModelItem>& items, ModelRevision& version) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::vector<ModelItem> result;
        try {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            result = impl_->items;
            version = impl_->revision;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        items.swap(result);
        return ErrorCode::SUCCESS;
    }

    ErrorCode MutableItemModel::item_count(std::size_t& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        result = impl_->items.size();
        return ErrorCode::SUCCESS;
    }

    ErrorCode MutableItemModel::item(std::size_t index,
                                     ModelItem& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (index >= impl_->items.size()) {
            return ErrorCode::MODEL_INDEX_OUT_OF_RANGE;
        }
        try {
            result = impl_->items[index];
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode MutableItemModel::insert(std::size_t index,
                                       const ModelItem& item_value,
                                       ModelChange& change) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        ModelListeners listeners;
        ModelChange next;
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            if (index > impl_->items.size()) {
                return ErrorCode::MODEL_INDEX_OUT_OF_RANGE;
            }
            ModelRevision next_revision = 0;
            if (!model_next_revision(impl_->revision, next_revision)) {
                return ErrorCode::MODEL_REVISION_EXHAUSTED;
            }
            next.revision = next_revision;
            next.kind = ModelChangeKind::INSERT;
            next.index = index;
            next.count = 1;
            try {
                model_prune(impl_->listeners);
                listeners = impl_->listeners;
                impl_->history.push_back(next);
                impl_->items.insert(impl_->items.begin() + index, item_value);
                impl_->revision = next_revision;
                change = next;
            } catch (...) {
                if (!impl_->history.empty() &&
                    impl_->history.back().revision == next_revision) {
                    impl_->history.pop_back();
                }
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
        model_notify(listeners, next);
        return ErrorCode::SUCCESS;
    }

    ErrorCode MutableItemModel::update(std::size_t index,
                                       const ModelItem& item_value,
                                       ModelChange& change) noexcept {
        return impl_ ? impl_->update(index, item_value, nullptr, change)
                     : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode MutableItemModel::update_if_revision(
        std::size_t index, const ModelItem& item_value, ModelRevision expected,
        ModelChange& change) noexcept {
        return impl_ ? impl_->update(index, item_value, &expected, change)
                     : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode MutableItemModel::Impl::update(std::size_t index,
                                             const ModelItem& item_value,
                                             const ModelRevision* expected,
                                             ModelChange& change) noexcept {
        ModelListeners observers;
        ModelChange next;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (expected && *expected != revision) {
                return ErrorCode::INVALID_STATE;
            }
            if (index >= items.size()) {
                return ErrorCode::MODEL_INDEX_OUT_OF_RANGE;
            }
            if (items[index].key == item_value.key &&
                items[index].text == item_value.text &&
                items[index].enabled == item_value.enabled) {
                change.revision = revision;
                change.kind = ModelChangeKind::UPDATE;
                change.index = index;
                change.count = 0;
                return ErrorCode::SUCCESS;
            }
            ModelRevision next_revision = 0;
            if (!model_next_revision(revision, next_revision)) {
                return ErrorCode::MODEL_REVISION_EXHAUSTED;
            }
            next.revision = next_revision;
            next.kind = ModelChangeKind::UPDATE;
            next.index = index;
            next.count = 1;
            try {
                ModelItem copy = item_value;
                model_prune(listeners);
                observers = listeners;
                history.push_back(next);
                // All remaining operations commit without allocating.
                items[index].key.swap(copy.key);
                items[index].text.swap(copy.text);
                items[index].enabled = copy.enabled;
                revision = next_revision;
                change = next;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
        model_notify(observers, next);
        return ErrorCode::SUCCESS;
    }

    ErrorCode MutableItemModel::remove(std::size_t index,
                                       ModelChange& change) noexcept {
        return impl_ ? impl_->remove(index, nullptr, change)
                     : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode MutableItemModel::remove_if_revision(
        std::size_t index, ModelRevision expected_revision,
        ModelChange& change) noexcept {
        return impl_ ? impl_->remove(index, &expected_revision, change)
                     : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode MutableItemModel::Impl::remove(std::size_t index,
                                             const ModelRevision* expected,
                                             ModelChange& change) noexcept {
        ModelListeners observers;
        ModelChange next;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (expected && *expected != revision) {
                return ErrorCode::INVALID_STATE;
            }
            if (index >= items.size()) {
                return ErrorCode::MODEL_INDEX_OUT_OF_RANGE;
            }
            ModelRevision next_revision = 0;
            if (!model_next_revision(revision, next_revision)) {
                return ErrorCode::MODEL_REVISION_EXHAUSTED;
            }
            next.revision = next_revision;
            next.kind = ModelChangeKind::REMOVE;
            next.index = index;
            next.count = 1;
            try {
                model_prune(listeners);
                observers = listeners;
                history.push_back(next);
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            // Move the removed row to the end with non-allocating swaps.
            for (std::size_t i = index; i < items.size() - 1; ++i) {
                items[i].key.swap(items[i + 1].key);
                items[i].text.swap(items[i + 1].text);
                std::swap(items[i].enabled, items[i + 1].enabled);
            }
            items.pop_back();
            revision = next_revision;
            change = next;
        }
        model_notify(observers, next);
        return ErrorCode::SUCCESS;
    }

    ErrorCode MutableItemModel::clear(ModelChange& change) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        ModelListeners listeners;
        ModelChange next;
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            if (impl_->items.empty()) {
                change.revision = impl_->revision;
                change.kind = ModelChangeKind::RESET;
                change.index = 0;
                change.count = 0;
                return ErrorCode::SUCCESS;
            }
            ModelRevision next_revision = 0;
            if (!model_next_revision(impl_->revision, next_revision)) {
                return ErrorCode::MODEL_REVISION_EXHAUSTED;
            }
            next.revision = next_revision;
            next.kind = ModelChangeKind::RESET;
            next.count = impl_->items.size();
            try {
                model_prune(impl_->listeners);
                listeners = impl_->listeners;
                impl_->history.push_back(next);
                impl_->items.clear();
                impl_->revision = next_revision;
                change = next;
            } catch (...) {
                if (!impl_->history.empty() &&
                    impl_->history.back().revision == next_revision) {
                    impl_->history.pop_back();
                }
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
        model_notify(listeners, next);
        return ErrorCode::SUCCESS;
    }

    ErrorCode MutableItemModel::subscribe(
        ModelObserver& observer, ModelSubscription& subscription) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::shared_ptr<ModelSubscriptionState> state;
        try {
            state = std::make_shared<ModelSubscriptionState>(&observer);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        // A callback being drained can read this model.
        subscription.reset();
        std::lock_guard<std::mutex> lock(impl_->mutex);
        try {
            model_prune(impl_->listeners);
            impl_->listeners.push_back(state);
            subscription.install(std::move(state));
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode MutableItemModel::changes_since(
        ModelRevision after, std::vector<ModelChange>& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (after > impl_->revision) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        try {
            result.clear();
            for (const auto& change : impl_->history) {
                if (change.revision > after) {
                    result.push_back(change);
                }
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    ModelRevision MutableItemModel::revision() const noexcept {
        if (!impl_) {
            return 0;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->revision;
    }
}  // namespace view_ferry
