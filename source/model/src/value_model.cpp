// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <limits>
#include <mutex>
#include <new>
#include <utility>
#include <vector>
#include <view_ferry/value_model.hpp>

#include "model_impl.hpp"

namespace view_ferry {
    namespace {
        bool valid_value_kind(ModelValueKind kind) noexcept {
            return kind == ModelValueKind::EMPTY ||
                   kind == ModelValueKind::BOOLEAN ||
                   kind == ModelValueKind::INTEGER ||
                   kind == ModelValueKind::REAL || kind == ModelValueKind::TEXT;
        }

        bool equal_value(const ModelValue& left,
                         const ModelValue& right) noexcept {
            if (left.kind != right.kind) {
                return false;
            }
            switch (left.kind) {
                case ModelValueKind::BOOLEAN:
                    return left.boolean_value == right.boolean_value;
                case ModelValueKind::INTEGER:
                    return left.integer_value == right.integer_value;
                case ModelValueKind::REAL:
                    return left.real_value == right.real_value;
                case ModelValueKind::TEXT:
                    return left.text_value == right.text_value;
                case ModelValueKind::EMPTY:
                    return true;
            }
            return false;
        }
    }  // namespace

    struct MutableValueModel::Impl {
        ModelValue value;
        ModelRevision revision = 0;
        std::vector<ModelChange> history;
        ModelListeners listeners;
        mutable std::mutex mutex;
    };

    MutableValueModel::MutableValueModel(const ModelValue& initial) noexcept
        : impl_(new (std::nothrow) Impl) {
        if (impl_) {
            try {
                impl_->value = initial;
            } catch (...) {
                delete impl_;
                impl_ = nullptr;
            }
        }
    }

    MutableValueModel::~MutableValueModel() noexcept {
        if (impl_) {
            model_cancel_listeners(impl_->listeners);
        }
        delete impl_;
    }

    ErrorCode ValueModel::snapshot(ModelValue& value,
                                   ModelRevision& version) const noexcept {
        for (int attempt = 0; attempt < 4; ++attempt) {
            const auto before = revision();
            ModelValue copy;
            const auto result = read(copy);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            if (before == revision()) {
                value = std::move(copy);
                version = before;
                return ErrorCode::SUCCESS;
            }
        }
        return ErrorCode::INVALID_STATE;
    }

    ErrorCode MutableValueModel::read(ModelValue& result) const noexcept {
        ModelRevision ignored = 0;
        return snapshot(result, ignored);
    }

    ErrorCode MutableValueModel::snapshot(
        ModelValue& result, ModelRevision& version) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        try {
            ModelValue copy = impl_->value;
            result = std::move(copy);
            version = impl_->revision;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode MutableValueModel::write(const ModelValue& value,
                                       ModelChange& change) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (!valid_value_kind(value.kind)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        ModelListeners listeners;
        // Keep the notification stable if a reentrant write reuses change.
        ModelChange next;
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            if (equal_value(impl_->value, value)) {
                change.revision = impl_->revision;
                change.kind = ModelChangeKind::VALUE;
                change.index = 0;
                change.count = 0;
                return ErrorCode::SUCCESS;
            }
            ModelRevision next_revision = 0;
            if (!model_next_revision(impl_->revision, next_revision)) {
                return ErrorCode::MODEL_REVISION_EXHAUSTED;
            }
            next.revision = next_revision;
            next.kind = ModelChangeKind::VALUE;
            next.count = 1;
            try {
                model_prune(impl_->listeners);
                listeners = impl_->listeners;
                impl_->history.push_back(next);
                ModelValue copy = value;
                impl_->value = std::move(copy);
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

    ErrorCode MutableValueModel::subscribe(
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

    ErrorCode MutableValueModel::changes_since(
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

    ModelRevision MutableValueModel::revision() const noexcept {
        if (!impl_) {
            return 0;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->revision;
    }
}  // namespace view_ferry
