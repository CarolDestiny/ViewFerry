// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/observation_session.hpp>

namespace view_ferry {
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
}  // namespace view_ferry
