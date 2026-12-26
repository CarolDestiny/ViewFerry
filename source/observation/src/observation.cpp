// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <atomic>
#include <limits>
#include <mutex>
#include <new>
#include <utility>
#include <view_ferry/observation.hpp>

#include "observation_tree.hpp"

namespace view_ferry {
    namespace {
        std::atomic<ObservationIdentity> next_window_identity(1);

        ObservationIdentity allocate_window_identity() noexcept {
            auto identity = next_window_identity.fetch_add(
                1, std::memory_order_relaxed);
            if (identity == OBSERVATION_ROOT) {
                identity = next_window_identity.fetch_add(
                    1, std::memory_order_relaxed);
            }
            return identity;
        }

        bool has_control(const std::vector<ObservationControl>& controls,
                         ObservationIdentity identity) noexcept {
            for (const auto& control : controls) {
                if (control.identity == identity) {
                    return true;
                }
            }
            return false;
        }

        ObservationControl* find_control(
            std::vector<ObservationControl>& controls,
            ObservationIdentity identity) noexcept {
            for (auto& control : controls) {
                if (control.identity == identity) {
                    return &control;
                }
            }
            return nullptr;
        }

        const ObservationControl* find_control(
            const std::vector<ObservationControl>& controls,
            ObservationIdentity identity) noexcept {
            for (const auto& control : controls) {
                if (control.identity == identity) {
                    return &control;
                }
            }
            return nullptr;
        }

        bool is_descendant(const std::vector<ObservationControl>& controls,
                           ObservationIdentity identity,
                           ObservationIdentity ancestor) noexcept {
            const auto* control = find_control(controls, identity);
            while (control && control->parent != OBSERVATION_ROOT) {
                if (control->parent == ancestor) {
                    return true;
                }
                control = find_control(controls, control->parent);
            }
            return false;
        }

        void erase_subtree(std::vector<ObservationControl>& controls,
                           ObservationIdentity identity) noexcept {
            // Keep every parent reachable until all descendants are marked.
            for (auto& control : controls) {
                if (is_descendant(controls, control.identity, identity)) {
                    control.parent = identity;
                }
            }
            controls.erase(
                std::remove_if(controls.begin(), controls.end(),
                               [identity](const ObservationControl& c) {
                                   return c.identity == identity ||
                                          c.parent == identity;
                               }),
                controls.end());
        }

        bool next_revision(ObservationRevision current,
                           ObservationRevision& result) noexcept {
            if (current == (std::numeric_limits<ObservationRevision>::max)()) {
                return false;
            }
            result = current + 1;
            return true;
        }
    }  // namespace

    struct ObservationHost::Impl {
        Impl() noexcept : window_identity(allocate_window_identity()) {}

        ObservationIdentity window_identity = OBSERVATION_ROOT;
        ObservationIdentity next_identity = 1;
        ObservationRevision current_revision = 0;
        std::vector<ObservationControl> controls;
        std::vector<ObservationChange> changes;
        std::mutex mutex;
    };

    ObservationHost::ObservationHost() noexcept
        : impl_(new (std::nothrow) Impl) {}

    ObservationHost::~ObservationHost() noexcept { delete impl_; }

    ErrorCode ObservationHost::attach(ObservationIdentity parent,
                                      const std::string& type,
                                      ObservationIdentity& identity,
                                      ObservationChange& change) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (type.empty() ||
            (parent != OBSERVATION_ROOT &&
             !has_control(impl_->controls, parent)) ||
            impl_->next_identity == OBSERVATION_ROOT) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        ObservationControl control;
        ObservationChange next;
        try {
            control.identity = impl_->next_identity;
            control.parent = parent;
            control.type = type;
            next.kind = ObservationChangeKind::ADD;
            next.window = impl_->window_identity;
            next.identity = control.identity;
            next.parent = parent;
            next.type = type;
            if (!next_revision(impl_->current_revision, next.revision)) {
                return ErrorCode::INVALID_STATE;
            }
            impl_->changes.push_back(next);
            impl_->controls.push_back(std::move(control));
        } catch (...) {
            if (!impl_->changes.empty() &&
                impl_->changes.back().revision == next.revision) {
                impl_->changes.pop_back();
            }
            return ErrorCode::OUT_OF_MEMORY;
        }
        identity = next.identity;
        change = std::move(next);
        impl_->current_revision = change.revision;
        ++impl_->next_identity;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationHost::detach(ObservationIdentity identity,
                                      ObservationChange& change) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (identity == OBSERVATION_ROOT ||
            !has_control(impl_->controls, identity)) {
            return ErrorCode::INVALID_STATE;
        }
        ObservationChange next;
        next.kind = ObservationChangeKind::REMOVE;
        next.window = impl_->window_identity;
        next.identity = identity;
        if (!next_revision(impl_->current_revision, next.revision)) {
            return ErrorCode::INVALID_STATE;
        }
        try {
            impl_->changes.push_back(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        erase_subtree(impl_->controls, identity);
        impl_->current_revision = next.revision;
        change = std::move(next);
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationHost::set_property(
        ObservationIdentity identity, const std::string& name,
        const std::string& value, ObservationChange& change) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        auto* control = find_control(impl_->controls, identity);
        if (!control || name.empty()) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        ObservationChange next;
        try {
            next.kind = ObservationChangeKind::PROPERTY;
            next.window = impl_->window_identity;
            next.identity = identity;
            next.property_name = name;
            next.property_value = value;
            if (!next_revision(impl_->current_revision, next.revision)) {
                return ErrorCode::INVALID_STATE;
            }
            impl_->changes.push_back(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        try {
            for (auto& property : control->properties) {
                if (property.name == name) {
                    property.value = value;
                    goto committed;
                }
            }
            control->properties.push_back({name, value});
        } catch (...) {
            if (!impl_->changes.empty() &&
                impl_->changes.back().revision == next.revision) {
                impl_->changes.pop_back();
            }
            return ErrorCode::OUT_OF_MEMORY;
        }
    committed:
        impl_->current_revision = next.revision;
        change = std::move(next);
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationHost::record_action(
        ObservationIdentity identity, const std::string& action,
        ObservationChange& change) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (action.empty() || !has_control(impl_->controls, identity)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        ObservationChange next;
        try {
            next.kind = ObservationChangeKind::ACTION;
            next.window = impl_->window_identity;
            next.identity = identity;
            next.action = action;
            if (!next_revision(impl_->current_revision, next.revision)) {
                return ErrorCode::INVALID_STATE;
            }
            impl_->changes.push_back(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        impl_->current_revision = next.revision;
        change = std::move(next);
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationHost::record_action_if_revision(
        ObservationIdentity identity, const std::string& action,
        ObservationRevision expected_revision,
        ObservationChange& change) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (impl_->current_revision != expected_revision) {
            return ErrorCode::INVALID_STATE;
        }
        if (action.empty() || !has_control(impl_->controls, identity)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        ObservationChange next;
        try {
            next.kind = ObservationChangeKind::ACTION;
            next.window = impl_->window_identity;
            next.identity = identity;
            next.action = action;
            if (!next_revision(impl_->current_revision, next.revision)) {
                return ErrorCode::INVALID_STATE;
            }
            impl_->changes.push_back(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        impl_->current_revision = next.revision;
        change = std::move(next);
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationHost::subscribe(
        ObservationSnapshot& result, ObservationRevision& cursor) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        ObservationSnapshot next;
        try {
            next.window = impl_->window_identity;
            next.revision = impl_->current_revision;
            next.controls = impl_->controls;
            result = std::move(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        cursor = result.revision;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationHost::changes_since(
        ObservationRevision after,
        std::vector<ObservationChange>& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (after > impl_->current_revision) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        std::vector<ObservationChange> next;
        try {
            // The retained log starts at revision one and has no gaps.
            next.assign(
                impl_->changes.begin() + static_cast<std::size_t>(after),
                impl_->changes.end());
            result = std::move(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationHost::read_page(
        ObservationCursor after, std::size_t limit, ObservationPage& result,
        ObservationRevision through) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (!limit || after.window == OBSERVATION_ROOT) {
            return ErrorCode::INVALID_ARGUMENT;
        }

        ObservationPage page;
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            if (after.window != impl_->window_identity) {
                return ErrorCode::INVALID_STATE;
            }
            const auto current = impl_->current_revision;
            page.through = through ? through : current;
            if (page.through > current || after.revision > page.through) {
                return ErrorCode::INVALID_ARGUMENT;
            }

            // Revisions start at one. Clamp before adding to handle SIZE_MAX
            // without wrapping or allocating for a caller-supplied capacity.
            const auto remaining =
                static_cast<std::size_t>(page.through - after.revision);
            const auto count = (std::min)(remaining, limit);
            const auto first = impl_->changes.begin() +
                               static_cast<std::size_t>(after.revision);
            try {
                page.changes.assign(first, first + count);
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            page.next = {after.window, after.revision + count};
        }
        // Release the caller's previous page outside the writer lock.
        result = std::move(page);
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationHost::snapshot_and_changes_since(
        ObservationRevision after, ObservationSnapshot& snapshot,
        std::vector<ObservationChange>& changes) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (after > impl_->current_revision) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        ObservationSnapshot next_snapshot;
        std::vector<ObservationChange> next_changes;
        try {
            next_snapshot.window = impl_->window_identity;
            next_snapshot.revision = impl_->current_revision;
            next_snapshot.controls = impl_->controls;
            next_changes.assign(
                impl_->changes.begin() + static_cast<std::size_t>(after),
                impl_->changes.end());
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        snapshot = std::move(next_snapshot);
        changes = std::move(next_changes);
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationHost::snapshot_at(
        ObservationRevision revision, ObservationSnapshot& result) const
        noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (revision > impl_->current_revision) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        ObservationSnapshot initial;
        initial.window = impl_->window_identity;
        initial.revision = 0;
        ObservationReplica replica;
        if (replica.apply_snapshot(initial) != ErrorCode::SUCCESS) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        for (const auto& change : impl_->changes) {
            if (change.revision > revision) {
                break;
            }
            const auto apply_result = replica.apply_change(change);
            if (apply_result != ErrorCode::SUCCESS) {
                return ErrorCode::INVALID_STATE;
            }
        }
        ObservationSnapshot next;
        const auto snapshot_result = replica.snapshot(next);
        if (snapshot_result != ErrorCode::SUCCESS) {
            return snapshot_result;
        }
        result = std::move(next);
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationHost::snapshot(
        ObservationSnapshot& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        ObservationSnapshot next;
        try {
            next.window = impl_->window_identity;
            next.revision = impl_->current_revision;
            next.controls = impl_->controls;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        result = std::move(next);
        return ErrorCode::SUCCESS;
    }

    ObservationRevision ObservationHost::revision() const noexcept {
        if (!impl_) {
            return 0;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->current_revision;
    }

    struct ObservationReplica::Impl {
        ObservationSnapshot state;
        std::mutex mutex;
    };

    ObservationReplica::ObservationReplica() noexcept
        : impl_(new (std::nothrow) Impl) {}

    ObservationReplica::~ObservationReplica() noexcept { delete impl_; }

    ErrorCode ObservationReplica::apply_snapshot(
        const ObservationSnapshot& snapshot) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (!observation_detail::valid_tree(snapshot)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        ObservationSnapshot next;
        try {
            next = snapshot;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        impl_->state = std::move(next);
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationReplica::apply_change(
        const ObservationChange& change) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (change.window != OBSERVATION_ROOT &&
            change.window != impl_->state.window) {
            return ErrorCode::INVALID_STATE;
        }
        if (change.revision <= impl_->state.revision) {
            return ErrorCode::SUCCESS;
        }
        if (change.revision != impl_->state.revision + 1 ||
            change.identity == OBSERVATION_ROOT) {
            return ErrorCode::INVALID_STATE;
        }
        if (change.kind == ObservationChangeKind::ADD) {
            if (change.type.empty() ||
                (change.parent != OBSERVATION_ROOT &&
                 !has_control(impl_->state.controls, change.parent)) ||
                has_control(impl_->state.controls, change.identity)) {
                return ErrorCode::INVALID_STATE;
            }
            try {
                ObservationControl control;
                control.identity = change.identity;
                control.parent = change.parent;
                control.type = change.type;
                impl_->state.controls.push_back(std::move(control));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        } else if (change.kind == ObservationChangeKind::REMOVE) {
            if (!has_control(impl_->state.controls, change.identity)) {
                return ErrorCode::INVALID_STATE;
            }
            erase_subtree(impl_->state.controls, change.identity);
        } else if (change.kind == ObservationChangeKind::PROPERTY) {
            auto* control =
                find_control(impl_->state.controls, change.identity);
            if (!control || change.property_name.empty()) {
                return ErrorCode::INVALID_STATE;
            }
            try {
                for (auto& property : control->properties) {
                    if (property.name == change.property_name) {
                        property.value = change.property_value;
                        goto property_committed;
                    }
                }
                control->properties.push_back(
                    {change.property_name, change.property_value});
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        property_committed:;
        } else {
            if (change.action.empty() ||
                !has_control(impl_->state.controls, change.identity)) {
                return ErrorCode::INVALID_STATE;
            }
        }
        impl_->state.revision = change.revision;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationReplica::snapshot(
        ObservationSnapshot& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        try {
            result = impl_->state;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    ObservationRevision ObservationReplica::revision() const noexcept {
        if (!impl_) {
            return 0;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->state.revision;
    }
}  // namespace view_ferry
