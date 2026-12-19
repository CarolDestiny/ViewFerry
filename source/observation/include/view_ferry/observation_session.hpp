// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_SESSION_HPP_
#define VIEW_FERRY_OBSERVATION_SESSION_HPP_

#include <cstdint>
#include <view_ferry/error.hpp>
#include <view_ferry/observation.hpp>

namespace view_ferry {
    constexpr std::uint16_t OBSERVATION_SESSION_PROTOCOL_VERSION = 1;

    enum class ObservationSessionDecision : std::uint8_t {
        SNAPSHOT,
        CHANGES,
        REJECTED,
    };

    enum class ObservationSessionRejection : std::uint8_t {
        NONE,
        UNSUPPORTED_VERSION,
        WINDOW_UNAVAILABLE,
        INVALID_REVISION,
    };

    struct ObservationSessionHello {
        std::uint16_t protocol_version =
            OBSERVATION_SESSION_PROTOCOL_VERSION;
        ObservationIdentity requested_window = OBSERVATION_ROOT;
        ObservationIdentity last_window = OBSERVATION_ROOT;
        ObservationRevision last_revision = 0;
    };

    struct ObservationSessionHostState {
        std::uint16_t protocol_version =
            OBSERVATION_SESSION_PROTOCOL_VERSION;
        ObservationIdentity window = OBSERVATION_ROOT;
        ObservationRevision current_revision = 0;
        ObservationRevision first_retained_revision = 1;
    };

    struct ObservationSessionDecisionResult {
        ObservationSessionDecision decision =
            ObservationSessionDecision::REJECTED;
        ObservationSessionRejection rejection =
            ObservationSessionRejection::NONE;
        ObservationIdentity window = OBSERVATION_ROOT;
        ObservationRevision revision = 0;
    };

    ErrorCode observation_session_decide(
        const ObservationSessionHello& hello,
        const ObservationSessionHostState& host,
        ObservationSessionDecisionResult& result) noexcept;
}  // namespace view_ferry

#endif  // VIEW_FERRY_OBSERVATION_SESSION_HPP_
