// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_INTERACTION_HPP_
#define VIEW_FERRY_OBSERVATION_INTERACTION_HPP_

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
#include <view_ferry/observation_session.hpp>

namespace view_ferry {
    enum class InteractionRole : std::uint8_t;
    struct InteractionAccess;
    enum class InteractionKind : std::uint8_t;
    struct InteractionRequest;
    enum class InteractionStatus : std::uint8_t;
    struct InteractionResult;
}  // namespace view_ferry

enum class view_ferry::InteractionRole : std::uint8_t {
    VIEWER,
    CONTROLLER,
    AGENT
};

// Trusted host input. Reuse a client only for the same authenticated
// principal, including after reconnect. Never deserialize this from a peer.
struct view_ferry::InteractionAccess {
    std::uint64_t client = 0;
    InteractionRole role = InteractionRole::VIEWER;
    ObservationSessionConnectionState connection =
        ObservationSessionConnectionState::CLOSED;
    ObservationSessionAccessPolicy policy;
    std::vector<ObservationIdentity> click_targets;
    // Optional host-owned revocation switch. Keep it alive through interact().
    // The window thread checks it before admitting a click or a receipt.
    const std::atomic<bool>* clicks_enabled = nullptr;
};

enum class view_ferry::InteractionKind : std::uint8_t {
    QUERY = 1,
    INVOKE = 2,
    RECEIPT = 3,
};

struct view_ferry::InteractionRequest {
    InteractionKind kind = InteractionKind::QUERY;
    std::uint64_t sequence = 0;
    ObservationIdentity window = OBSERVATION_ROOT;
    ObservationRevision expected_revision = 0;
    ObservationIdentity identity = OBSERVATION_ROOT;
    std::string action;
    std::string argument;
};

enum class view_ferry::InteractionStatus : std::uint8_t {
    UNKNOWN = 0,
    SNAPSHOT,
    APPLIED,
    DENIED,
    INVALID_REQUEST,
    STALE,
    UNAVAILABLE,
    CONFLICT,
    PENDING,
};

struct view_ferry::InteractionResult {
    InteractionStatus status = InteractionStatus::UNKNOWN;
    std::uint64_t sequence = 0;
    ObservationRevision action_revision = 0;
    ObservationRevision result_revision = 0;
    // Only SNAPSHOT carries data. The role is control.type, the name
    // is its filtered text property and properties describe its state.
    ObservationSnapshot snapshot;
    std::vector<ObservationIdentity> click_targets;

    ObservationIdentity find_unique(const std::string& role,
                                    const std::string& name) const noexcept;
    bool can_click(ObservationIdentity identity) const noexcept;
};

#endif  // VIEW_FERRY_OBSERVATION_INTERACTION_HPP_
