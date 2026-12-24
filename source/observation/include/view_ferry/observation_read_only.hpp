// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_READ_ONLY_HPP_
#define VIEW_FERRY_OBSERVATION_READ_ONLY_HPP_

#include <cstdint>
#include <string>
#include <vector>
#include <view_ferry/observation_transport.hpp>

namespace view_ferry {
    enum class ObservationReadOnlyKind : std::uint8_t;
    struct ObservationReadOnlyMessage;
}  // namespace view_ferry

// VFRO control records. The data frames themselves keep the VFOB v1 format.
enum class view_ferry::ObservationReadOnlyKind : std::uint8_t {
    HELLO = 1,
    SNAPSHOT = 2,
    CHANGES = 3,
    APPLIED = 4,
    RESYNC = 5,
    FINISH = 6,
    UNSUPPORTED_VERSION = 7,
    WINDOW_UNAVAILABLE = 8,
    INVALID_REVISION = 9,
};

struct view_ferry::ObservationReadOnlyMessage {
    ObservationReadOnlyKind kind = ObservationReadOnlyKind::HELLO;
    std::uint16_t version = OBSERVATION_SESSION_PROTOCOL_VERSION;
    // HELLO carries the previous cursor. Other messages carry this session.
    std::uint64_t session = 0;
    ObservationIdentity window = OBSERVATION_ROOT;
    ObservationRevision revision = 0;
    // SNAPSHOT may include a client size. Both zero leaves sizing local.
    std::uint16_t width = 0;
    std::uint16_t height = 0;
    // Only HELLO may select a window or declare presentation capabilities.
    ObservationIdentity requested_window = OBSERVATION_ROOT;
    std::vector<std::string> supported_types;
};

namespace view_ferry {
    ErrorCode observation_read_only_encode(
        const ObservationReadOnlyMessage& message,
        std::vector<std::uint8_t>& result) noexcept;

    ErrorCode observation_read_only_decode(
        const std::vector<std::uint8_t>& bytes,
        ObservationReadOnlyMessage& result) noexcept;

    // Resume only from the previous confirmed cursor of this viewer and
    // sharing policy. Pass a fresh (default) cursor if either has changed.
    ErrorCode observation_read_only_request(
        const ObservationReadOnlyMessage& hello,
        const ObservationReadOnlyMessage& confirmed,
        ObservationSessionHello& result) noexcept;

    ErrorCode observation_read_only_offer(
        std::uint64_t session, const ObservationSessionDecisionResult& decision,
        ObservationReadOnlyMessage& result) noexcept;

    // Only replace the last good state after the entire batch validates.
    // Before the first batch, leave state.window at OBSERVATION_ROOT.
    ErrorCode observation_read_only_apply(
        const ObservationReadOnlyMessage& offer,
        const ObservationTransportBatch& batch,
        ObservationSnapshot& state) noexcept;
}  // namespace view_ferry

#endif  // VIEW_FERRY_OBSERVATION_READ_ONLY_HPP_
