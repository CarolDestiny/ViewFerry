// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/observation_session.hpp>

#include <limits>
#include <utility>

namespace view_ferry {
    namespace {
        const ObservationControl* find_session_control(
            const ObservationSnapshot& snapshot,
            ObservationIdentity identity) noexcept {
            for (const auto& control : snapshot.controls) {
                if (control.identity == identity) {
                    return &control;
                }
            }
            return nullptr;
        }

        bool valid_session_snapshot(
            const ObservationSnapshot& snapshot) noexcept {
            if (snapshot.window == OBSERVATION_ROOT) {
                return false;
            }
            for (std::size_t i = 0; i < snapshot.controls.size(); ++i) {
                const auto& control = snapshot.controls[i];
                if (control.identity == OBSERVATION_ROOT ||
                    control.type.empty() ||
                    (control.parent != OBSERVATION_ROOT &&
                     !find_session_control(snapshot, control.parent))) {
                    return false;
                }
                for (std::size_t j = 0; j < i; ++j) {
                    if (snapshot.controls[j].identity == control.identity) {
                        return false;
                    }
                }
            }
            return true;
        }

        bool policy_selects(
            const ObservationSessionAccessPolicy& policy,
            ObservationIdentity identity) noexcept {
            if (policy.visible_controls.empty()) {
                return true;
            }
            for (const auto selected : policy.visible_controls) {
                if (selected == identity) {
                    return true;
                }
            }
            return false;
        }

        bool policy_requires(
            const ObservationSnapshot& snapshot,
            const ObservationSessionAccessPolicy& policy,
            ObservationIdentity identity) noexcept {
            for (const auto selected : policy.visible_controls) {
                const ObservationControl* control =
                    find_session_control(snapshot, selected);
                while (control) {
                    if (control->identity == identity) {
                        return true;
                    }
                    if (control->parent == OBSERVATION_ROOT) {
                        break;
                    }
                    control = find_session_control(snapshot, control->parent);
                }
            }
            return false;
        }

        bool has_session_identity(
            const ObservationSnapshot& snapshot,
            ObservationIdentity identity) noexcept {
            return find_session_control(snapshot, identity) != nullptr;
        }

        bool policy_hides_property(
            const ObservationSessionAccessPolicy& policy,
            const std::string& name) noexcept {
            for (const auto& hidden : policy.hidden_properties) {
                if (hidden == name) {
                    return true;
                }
            }
            return false;
        }

        bool policy_forbids_action(
            const ObservationSessionAccessPolicy& policy,
            const std::string& action) noexcept {
            for (const auto& forbidden : policy.forbidden_actions) {
                if (forbidden == action) {
                    return true;
                }
            }
            return false;
        }

        bool policy_disallows_input_action(
            const ObservationSessionAccessPolicy& policy,
            const std::string& action) noexcept {
            if (action == "focus") {
                return !policy.allow_focus;
            }
            if (action == "set_text" || action == "text_input" ||
                action == "set_selection") {
                return !policy.allow_text_editing;
            }
            return false;
        }
    }  // namespace

    ErrorCode observation_session_decide(
        const ObservationSessionHello& hello,
        const ObservationSessionHostState& host,
        ObservationSessionDecisionResult& result) noexcept {
        if (host.protocol_version != OBSERVATION_SESSION_PROTOCOL_VERSION ||
            host.window == OBSERVATION_ROOT ||
            host.first_retained_revision == 0 ||
            host.first_retained_revision - 1 > host.current_revision) {
            return ErrorCode::INVALID_ARGUMENT;
        }

        ObservationSessionDecisionResult next;
        next.window = host.window;
        next.revision = host.current_revision;
        if (hello.protocol_version != host.protocol_version) {
            next.rejection = ObservationSessionRejection::UNSUPPORTED_VERSION;
            result = next;
            return ErrorCode::SUCCESS;
        }
        if (hello.requested_window != OBSERVATION_ROOT &&
            hello.requested_window != host.window) {
            next.rejection = ObservationSessionRejection::WINDOW_UNAVAILABLE;
            result = next;
            return ErrorCode::SUCCESS;
        }
        if (hello.last_revision > host.current_revision) {
            next.rejection = ObservationSessionRejection::INVALID_REVISION;
            result = next;
            return ErrorCode::SUCCESS;
        }

        if (hello.last_window == host.window &&
            hello.last_revision >= host.first_retained_revision - 1) {
            next.decision = ObservationSessionDecision::CHANGES;
        } else {
            next.decision = ObservationSessionDecision::SNAPSHOT;
        }
        result = next;
        return ErrorCode::SUCCESS;
    }

    bool observation_session_type_supported(
        const std::vector<std::string>& supported_types,
        const std::string& type) noexcept {
        for (const auto& supported : supported_types) {
            if (supported == type) {
                return true;
            }
        }
        return false;
    }

    ErrorCode observation_session_evaluate_controls(
        const ObservationSnapshot& snapshot,
        const std::vector<std::string>& supported_types,
        std::vector<ObservationSessionControlSupport>& result) noexcept {
        for (const auto& control : snapshot.controls) {
            if (control.identity == OBSERVATION_ROOT || control.type.empty()) {
                return ErrorCode::INVALID_ARGUMENT;
            }
        }
        try {
            std::vector<ObservationSessionControlSupport> next;
            next.reserve(snapshot.controls.size());
            for (const auto& control : snapshot.controls) {
                ObservationSessionControlSupport support;
                support.identity = control.identity;
                support.supported = observation_session_type_supported(
                    supported_types, control.type);
                support.render_kind =
                    support.supported
                        ? ObservationSessionControlRenderKind::NATIVE
                        : ObservationSessionControlRenderKind::UNSUPPORTED_PLACEHOLDER;
                next.push_back(support);
            }
            result.swap(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    bool observation_session_role_can_act(
        ObservationSessionClientRole role) noexcept {
        return role == ObservationSessionClientRole::CONTROLLER;
    }

    ErrorCode observation_session_decide_action(
        const ObservationSessionActionRequest& request,
        const ObservationSnapshot& snapshot,
        const ObservationSessionAccessPolicy& policy,
        ObservationSessionActionDecision& result) noexcept {
        if (!valid_session_snapshot(snapshot) ||
            request.window == OBSERVATION_ROOT ||
            request.identity == OBSERVATION_ROOT || request.action.empty()) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (request.window != snapshot.window) {
            ObservationSessionActionDecision next;
            next.rejection = ObservationSessionActionRejection::WINDOW_UNAVAILABLE;
            result = next;
            return ErrorCode::SUCCESS;
        }
        if (request.connection_state ==
            ObservationSessionConnectionState::CLOSED) {
            ObservationSessionActionDecision next;
            next.rejection = ObservationSessionActionRejection::CONNECTION_CLOSED;
            result = next;
            return ErrorCode::SUCCESS;
        }
        if (request.host_state ==
            ObservationSessionHostLifecycleState::CLOSED) {
            ObservationSessionActionDecision next;
            next.rejection = ObservationSessionActionRejection::HOST_CLOSED;
            result = next;
            return ErrorCode::SUCCESS;
        }
        if (!observation_session_role_can_act(request.role)) {
            ObservationSessionActionDecision next;
            next.rejection = ObservationSessionActionRejection::READ_ONLY;
            result = next;
            return ErrorCode::SUCCESS;
        }
        if (request.expected_revision != snapshot.revision) {
            ObservationSessionActionDecision next;
            next.rejection = ObservationSessionActionRejection::STALE_STATE;
            result = next;
            return ErrorCode::SUCCESS;
        }
        if (!find_session_control(snapshot, request.identity)) {
            ObservationSessionActionDecision next;
            next.rejection = ObservationSessionActionRejection::TARGET_UNAVAILABLE;
            result = next;
            return ErrorCode::SUCCESS;
        }
        if (!policy.sharing_enabled) {
            ObservationSessionActionDecision next;
            next.rejection = ObservationSessionActionRejection::SHARING_DISABLED;
            result = next;
            return ErrorCode::SUCCESS;
        }

        ObservationSnapshot visible;
        const auto filter_result = observation_session_filter_snapshot(
            snapshot, policy, visible);
        if (filter_result != ErrorCode::SUCCESS) {
            return filter_result;
        }
        if (!find_session_control(visible, request.identity)) {
            ObservationSessionActionDecision next;
            next.rejection = ObservationSessionActionRejection::TARGET_NOT_VISIBLE;
            result = next;
            return ErrorCode::SUCCESS;
        }
        if (policy_forbids_action(policy, request.action)) {
            ObservationSessionActionDecision next;
            next.rejection = ObservationSessionActionRejection::ACTION_NOT_ALLOWED;
            result = next;
            return ErrorCode::SUCCESS;
        }
        if (policy_disallows_input_action(policy, request.action)) {
            ObservationSessionActionDecision next;
            next.rejection = ObservationSessionActionRejection::ACTION_NOT_ALLOWED;
            result = next;
            return ErrorCode::SUCCESS;
        }
        ObservationSessionActionDecision next;
        next.accepted = true;
        result = next;
        return ErrorCode::SUCCESS;
    }

    ErrorCode observation_session_query_control(
        const ObservationHost& host,
        const ObservationSessionQueryRequest& request,
        const ObservationSessionAccessPolicy& policy,
        ObservationSessionQueryResult& result) noexcept {
        if (request.window == OBSERVATION_ROOT ||
            request.identity == OBSERVATION_ROOT) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        ObservationSessionQueryResult next;
        if (request.connection_state ==
            ObservationSessionConnectionState::CLOSED) {
            next.rejection = ObservationSessionQueryRejection::CONNECTION_CLOSED;
            result = next;
            return ErrorCode::SUCCESS;
        }
        ObservationSnapshot snapshot;
        const auto snapshot_result = host.snapshot(snapshot);
        if (snapshot_result != ErrorCode::SUCCESS) {
            return snapshot_result;
        }
        if (request.window != snapshot.window) {
            next.rejection =
                ObservationSessionQueryRejection::WINDOW_UNAVAILABLE;
            result = next;
            return ErrorCode::SUCCESS;
        }
        ObservationSnapshot visible;
        const auto filter_result = observation_session_filter_snapshot(
            snapshot, policy, visible);
        if (filter_result != ErrorCode::SUCCESS) {
            return filter_result;
        }
        const auto* control = find_session_control(visible, request.identity);
        if (control == nullptr) {
            next.rejection =
                ObservationSessionQueryRejection::TARGET_UNAVAILABLE;
            result = next;
            return ErrorCode::SUCCESS;
        }
        try {
            next.found = true;
            next.control = *control;
            result = std::move(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode observation_session_execute_action(
        ObservationHost& host,
        const ObservationSessionActionRequest& request,
        const ObservationSessionAccessPolicy& policy,
        ObservationSessionActionDecision& decision,
        ObservationChange& change) noexcept {
        if (request.host_state ==
            ObservationSessionHostLifecycleState::CLOSED) {
            ObservationSessionActionDecision next;
            next.rejection = ObservationSessionActionRejection::HOST_CLOSED;
            decision = next;
            return ErrorCode::SUCCESS;
        }
        ObservationSnapshot current;
        const auto snapshot_result = host.snapshot(current);
        if (snapshot_result != ErrorCode::SUCCESS) {
            return snapshot_result;
        }

        ObservationSessionActionDecision next_decision;
        const auto decision_result = observation_session_decide_action(
            request, current, policy, next_decision);
        if (decision_result != ErrorCode::SUCCESS) {
            return decision_result;
        }
        if (!next_decision.accepted) {
            decision = next_decision;
            return ErrorCode::SUCCESS;
        }

        ObservationChange next_change;
        const auto record_result = host.record_action_if_revision(
            request.identity, request.action, request.expected_revision,
            next_change);
        if (record_result != ErrorCode::SUCCESS) {
            next_decision.accepted = false;
            next_decision.rejection =
                record_result == ErrorCode::INVALID_STATE
                    ? ObservationSessionActionRejection::STALE_STATE
                    : ObservationSessionActionRejection::TARGET_UNAVAILABLE;
            decision = next_decision;
            return record_result == ErrorCode::INVALID_STATE
                       ? ErrorCode::SUCCESS
                       : record_result;
        }
        decision = next_decision;
        change = std::move(next_change);
        return ErrorCode::SUCCESS;
    }

    ErrorCode observation_session_execute_action(
        ObservationHost& host,
        const ObservationSessionActionRequest& request,
        const ObservationSessionAccessPolicy& policy,
        ObservationActionHandler& handler,
        ObservationSessionActionResult& result) noexcept {
        ObservationSessionActionDecision decision;
        ObservationChange change;
        const auto execute_result = observation_session_execute_action(
            host, request, policy, decision, change);
        if (execute_result != ErrorCode::SUCCESS) {
            return execute_result;
        }

        ObservationSessionActionResult next;
        try {
            next.decision = decision;
            next.change = change;
            next.recorded = decision.accepted;
            if (decision.accepted) {
                next.error = observation_session_notify_action(
                    change, handler, next.dispatch);
            }
            result = std::move(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return result.error;
    }

    ErrorCode observation_session_notify_action(
        const ObservationChange& change,
        ObservationActionHandler& handler) noexcept {
        ObservationSessionActionDispatchResult result;
        return observation_session_notify_action(change, handler, result);
    }

    ErrorCode observation_session_notify_action(
        const ObservationChange& change,
        ObservationActionHandler& handler,
        ObservationSessionActionDispatchResult& result) noexcept {
        if (change.kind != ObservationChangeKind::ACTION ||
            change.identity == OBSERVATION_ROOT || change.action.empty()) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        ObservationSessionActionDispatchResult next;
        next.invoked = true;
        next.callback_error = handler.on_action(change.identity, change.action);
        result = next;
        return next.callback_error;
    }

    ErrorCode observation_session_filter_snapshot(
        const ObservationSnapshot& snapshot,
        const ObservationSessionAccessPolicy& policy,
        ObservationSnapshot& result) noexcept {
        if (!valid_session_snapshot(snapshot)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        for (std::size_t i = 0; i < policy.visible_controls.size(); ++i) {
            const auto identity = policy.visible_controls[i];
            if (identity == OBSERVATION_ROOT ||
                !find_session_control(snapshot, identity)) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            for (std::size_t j = 0; j < i; ++j) {
                if (policy.visible_controls[j] == identity) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
            }
        }

        ObservationSnapshot next;
        try {
            next.window = snapshot.window;
            next.revision = snapshot.revision;
            if (policy.sharing_enabled) {
                for (const auto& control : snapshot.controls) {
                    if (policy_selects(policy, control.identity) ||
                        policy_requires(snapshot, policy, control.identity)) {
                        ObservationControl visible_control = control;
                        visible_control.properties.clear();
                        for (const auto& property : control.properties) {
                            if (!policy_hides_property(policy, property.name)) {
                                visible_control.properties.push_back(property);
                            }
                        }
                        next.controls.push_back(std::move(visible_control));
                    }
                }
            }
            result = std::move(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode observation_session_subscribe(
        const ObservationHost& host,
        const ObservationSessionAccessPolicy& policy,
        ObservationSnapshot& result,
        ObservationRevision& cursor) noexcept {
        ObservationSnapshot source;
        ObservationRevision source_cursor = 0;
        const auto subscribe_result = host.subscribe(source, source_cursor);
        if (subscribe_result != ErrorCode::SUCCESS) {
            return subscribe_result;
        }
        ObservationSnapshot filtered;
        const auto filter_result = observation_session_filter_snapshot(
            source, policy, filtered);
        if (filter_result != ErrorCode::SUCCESS) {
            return filter_result;
        }
        result = std::move(filtered);
        cursor = source_cursor;
        return ErrorCode::SUCCESS;
    }

    ErrorCode observation_session_filter_changes(
        const ObservationSnapshot& baseline,
        const std::vector<ObservationChange>& changes,
        const ObservationSessionAccessPolicy& policy,
        std::vector<ObservationChange>& result) noexcept {
        if (!valid_session_snapshot(baseline)) {
            return ErrorCode::INVALID_ARGUMENT;
        }

        ObservationSnapshot visible;
        const auto snapshot_result = observation_session_filter_snapshot(
            baseline, policy, visible);
        if (snapshot_result != ErrorCode::SUCCESS) {
            return snapshot_result;
        }

        std::vector<ObservationChange> next;
        if (!policy.sharing_enabled) {
            result.swap(next);
            return ErrorCode::SUCCESS;
        }

        ObservationReplica replica;
        const auto apply_result = replica.apply_snapshot(visible);
        if (apply_result != ErrorCode::SUCCESS) {
            return apply_result;
        }
        ObservationRevision expected = baseline.revision;
        try {
            for (const auto& change : changes) {
                if (expected == (std::numeric_limits<ObservationRevision>::max)() ||
                    change.revision != expected + 1) {
                    return ErrorCode::INVALID_STATE;
                }
                if (change.window != OBSERVATION_ROOT &&
                    change.window != baseline.window) {
                    return ErrorCode::INVALID_STATE;
                }

                ObservationSnapshot current;
                const auto current_result = replica.snapshot(current);
                if (current_result != ErrorCode::SUCCESS) {
                    return current_result;
                }
                bool visible_change = false;
                if (change.kind == ObservationChangeKind::ADD) {
                    visible_change = policy.visible_controls.empty() ||
                                     policy_selects(policy, change.identity);
                } else {
                    visible_change = has_session_identity(current,
                                                          change.identity);
                }
                if (!visible_change) {
                    return ErrorCode::INVALID_STATE;
                }
                if (change.kind == ObservationChangeKind::PROPERTY &&
                    policy_hides_property(policy, change.property_name)) {
                    return ErrorCode::INVALID_STATE;
                }
                next.push_back(change);
                const auto change_result = replica.apply_change(change);
                if (change_result != ErrorCode::SUCCESS) {
                    return change_result;
                }
                expected = change.revision;
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        result.swap(next);
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
