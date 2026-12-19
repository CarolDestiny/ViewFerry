// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/observation_session.hpp>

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
                        next.controls.push_back(control);
                    }
                }
            }
            result = std::move(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
