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
        std::vector<std::shared_ptr<ModelSubscriptionState>> listeners;
        mutable std::mutex mutex;
    };

    MutableItemModel::MutableItemModel() noexcept
        : impl_(new (std::nothrow) Impl) {}

    MutableItemModel::~MutableItemModel() noexcept { delete impl_; }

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
        std::vector<std::shared_ptr<ModelSubscriptionState>> listeners;
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            if (index > impl_->items.size()) {
                return ErrorCode::MODEL_INDEX_OUT_OF_RANGE;
            }
            ModelRevision next_revision = 0;
            if (!model_next_revision(impl_->revision, next_revision)) {
                return ErrorCode::MODEL_REVISION_EXHAUSTED;
            }
            ModelChange next;
            next.revision = next_revision;
            next.kind = ModelChangeKind::INSERT;
            next.index = index;
            next.count = 1;
            try {
                impl_->history.push_back(next);
                impl_->items.insert(impl_->items.begin() + index, item_value);
                impl_->revision = next_revision;
                change = next;
                listeners = impl_->listeners;
            } catch (...) {
                if (!impl_->history.empty() &&
                    impl_->history.back().revision == next_revision) {
                    impl_->history.pop_back();
                }
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
        model_notify(listeners, change);
        return ErrorCode::SUCCESS;
    }

    ErrorCode MutableItemModel::update(std::size_t index,
                                       const ModelItem& item_value,
                                       ModelChange& change) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::vector<std::shared_ptr<ModelSubscriptionState>> listeners;
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            if (index >= impl_->items.size()) {
                return ErrorCode::MODEL_INDEX_OUT_OF_RANGE;
            }
            if (impl_->items[index].key == item_value.key &&
                impl_->items[index].text == item_value.text &&
                impl_->items[index].enabled == item_value.enabled) {
                change.revision = impl_->revision;
                change.kind = ModelChangeKind::UPDATE;
                change.index = index;
                change.count = 0;
                return ErrorCode::SUCCESS;
            }
            ModelRevision next_revision = 0;
            if (!model_next_revision(impl_->revision, next_revision)) {
                return ErrorCode::MODEL_REVISION_EXHAUSTED;
            }
            ModelChange next;
            next.revision = next_revision;
            next.kind = ModelChangeKind::UPDATE;
            next.index = index;
            next.count = 1;
            try {
                impl_->history.push_back(next);
                impl_->items[index] = item_value;
                impl_->revision = next_revision;
                change = next;
                listeners = impl_->listeners;
            } catch (...) {
                if (!impl_->history.empty() &&
                    impl_->history.back().revision == next_revision) {
                    impl_->history.pop_back();
                }
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
        model_notify(listeners, change);
        return ErrorCode::SUCCESS;
    }

    ErrorCode MutableItemModel::remove(std::size_t index,
                                       ModelChange& change) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::vector<std::shared_ptr<ModelSubscriptionState>> listeners;
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            if (index >= impl_->items.size()) {
                return ErrorCode::MODEL_INDEX_OUT_OF_RANGE;
            }
            ModelRevision next_revision = 0;
            if (!model_next_revision(impl_->revision, next_revision)) {
                return ErrorCode::MODEL_REVISION_EXHAUSTED;
            }
            ModelChange next;
            next.revision = next_revision;
            next.kind = ModelChangeKind::REMOVE;
            next.index = index;
            next.count = 1;
            try {
                impl_->history.push_back(next);
                impl_->items.erase(impl_->items.begin() + index);
                impl_->revision = next_revision;
                change = next;
                listeners = impl_->listeners;
            } catch (...) {
                if (!impl_->history.empty() &&
                    impl_->history.back().revision == next_revision) {
                    impl_->history.pop_back();
                }
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
        model_notify(listeners, change);
        return ErrorCode::SUCCESS;
    }

    ErrorCode MutableItemModel::clear(ModelChange& change) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::vector<std::shared_ptr<ModelSubscriptionState>> listeners;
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
            ModelChange next;
            next.revision = next_revision;
            next.kind = ModelChangeKind::RESET;
            next.count = impl_->items.size();
            try {
                impl_->history.push_back(next);
                impl_->items.clear();
                impl_->revision = next_revision;
                change = next;
                listeners = impl_->listeners;
            } catch (...) {
                if (!impl_->history.empty() &&
                    impl_->history.back().revision == next_revision) {
                    impl_->history.pop_back();
                }
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
        model_notify(listeners, change);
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
        std::lock_guard<std::mutex> lock(impl_->mutex);
        try {
            subscription.reset();
            impl_->listeners.push_back(state);
            subscription.state_ = state;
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
