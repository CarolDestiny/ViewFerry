// SPDX-License-Identifier: Apache-2.0

#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>

#include <view_ferry/observation.hpp>
#include <view_ferry/observation_session.hpp>
#include <view_ferry/observation_wire.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    bool read_payload_size(const std::vector<std::uint8_t>& frame,
                           std::uint32_t& result) noexcept {
        view_ferry::ObservationWireFrameHeader header;
        if (view_ferry::observation_wire_decode_header(
                frame.data(), frame.size(), header) !=
            view_ferry::ErrorCode::SUCCESS) {
            return false;
        }
        result = header.payload_size;
        return true;
    }
}

int main() {
    using namespace view_ferry;

    ObservationHost host;
    ObservationIdentity identity = OBSERVATION_ROOT;
    ObservationChange change;
    VF_CHECK(host.attach(OBSERVATION_ROOT, "button", identity, change) ==
             ErrorCode::SUCCESS);
    VF_CHECK(host.set_property(identity, "text", "Save", change) ==
             ErrorCode::SUCCESS);

    ObservationSnapshot snapshot;
    VF_CHECK(host.snapshot(snapshot) == ErrorCode::SUCCESS);

    std::vector<std::uint8_t> frame;
    VF_CHECK(observation_wire_encode_snapshot(snapshot, frame) ==
             ErrorCode::SUCCESS);
    const auto snapshot_frame_bytes = frame.size();
    std::uint32_t snapshot_payload_bytes = 0;
    VF_CHECK(read_payload_size(frame, snapshot_payload_bytes));
    VF_CHECK(snapshot_payload_bytes == 50 && snapshot_frame_bytes == 78);

    VF_CHECK(host.set_property(identity, "text", "Save now", change) ==
             ErrorCode::SUCCESS);
    VF_CHECK(observation_wire_encode_change(identity, change, frame) ==
             ErrorCode::SUCCESS);
    const auto property_change_frame_bytes = frame.size();
    std::uint32_t property_change_payload_bytes = 0;
    VF_CHECK(read_payload_size(frame, property_change_payload_bytes));
    VF_CHECK(property_change_payload_bytes == 29 &&
             property_change_frame_bytes == 57);

    std::size_t repeated_payload_bytes = 0;
    std::size_t repeated_frame_bytes = 0;
    constexpr unsigned REPEATED_CHANGES = 8;
    for (unsigned index = 0; index != REPEATED_CHANGES; ++index) {
        const std::string value =
            std::string("State 0") + static_cast<char>('0' + index);
        VF_CHECK(host.set_property(identity, "text", value, change) ==
                 ErrorCode::SUCCESS);
        VF_CHECK(observation_wire_encode_change(identity, change, frame) ==
                 ErrorCode::SUCCESS);
        std::uint32_t payload_bytes = 0;
        VF_CHECK(read_payload_size(frame, payload_bytes));
        VF_CHECK(payload_bytes == 29 && frame.size() == 57);
        repeated_payload_bytes += payload_bytes;
        repeated_frame_bytes += frame.size();
    }
    VF_CHECK(repeated_payload_bytes == REPEATED_CHANGES * 29 &&
             repeated_frame_bytes == REPEATED_CHANGES * 57);

    std::printf("bandwidth_fixture_snapshot_payload_bytes=%u\n",
                snapshot_payload_bytes);
    std::printf("bandwidth_fixture_snapshot_frame_bytes=%zu\n",
                snapshot_frame_bytes);
    std::printf("bandwidth_fixture_property_change_payload_bytes=%u\n",
                property_change_payload_bytes);
    std::printf("bandwidth_fixture_property_change_frame_bytes=%zu\n",
                property_change_frame_bytes);
    std::printf("bandwidth_fixture_repeated_changes=%u\n",
                REPEATED_CHANGES);
    std::printf("bandwidth_fixture_repeated_payload_bytes=%zu\n",
                repeated_payload_bytes);
    std::printf("bandwidth_fixture_repeated_frame_bytes=%zu\n",
                repeated_frame_bytes);

    ObservationHost handoff_host;
    ObservationIdentity handoff_identity = OBSERVATION_ROOT;
    ObservationChange handoff_change;
    VF_CHECK(handoff_host.attach(OBSERVATION_ROOT, "button",
                                 handoff_identity, handoff_change) ==
             ErrorCode::SUCCESS);
    VF_CHECK(handoff_host.set_property(handoff_identity, "text", "Save",
                                       handoff_change) == ErrorCode::SUCCESS);

    ObservationSnapshot handoff_snapshot;
    ObservationRevision cursor = 0;
    VF_CHECK(handoff_host.subscribe(handoff_snapshot, cursor) ==
             ErrorCode::SUCCESS);
    for (unsigned index = 0; index != 3; ++index) {
        const std::string value =
            std::string("State 0") + static_cast<char>('0' + index);
        VF_CHECK(handoff_host.set_property(handoff_identity, "text", value,
                                           handoff_change) ==
                 ErrorCode::SUCCESS);
    }

    std::vector<ObservationChange> handoff_changes;
    VF_CHECK(handoff_host.changes_since(cursor, handoff_changes) ==
                 ErrorCode::SUCCESS &&
             handoff_changes.size() == 3);

    VF_CHECK(observation_wire_encode_snapshot(handoff_snapshot, frame) ==
             ErrorCode::SUCCESS);
    const auto handoff_snapshot_frame_bytes = frame.size();
    std::uint32_t handoff_snapshot_payload_bytes = 0;
    VF_CHECK(read_payload_size(frame, handoff_snapshot_payload_bytes));
    VF_CHECK(handoff_snapshot_payload_bytes == 50 &&
             handoff_snapshot_frame_bytes == 78);

    std::size_t handoff_changes_payload_bytes = 0;
    std::size_t handoff_changes_frame_bytes = 0;
    for (const auto& next_change : handoff_changes) {
        VF_CHECK(observation_wire_encode_change(handoff_snapshot.window,
                                                next_change,
                                                frame) == ErrorCode::SUCCESS);
        std::uint32_t payload_bytes = 0;
        VF_CHECK(read_payload_size(frame, payload_bytes));
        VF_CHECK(payload_bytes == 29 && frame.size() == 57);
        handoff_changes_payload_bytes += payload_bytes;
        handoff_changes_frame_bytes += frame.size();
    }
    VF_CHECK(handoff_changes_payload_bytes == 87 &&
             handoff_changes_frame_bytes == 171);
    VF_CHECK(handoff_snapshot_payload_bytes + handoff_changes_payload_bytes ==
                 137 &&
             handoff_snapshot_frame_bytes + handoff_changes_frame_bytes ==
                 249);
    std::printf("bandwidth_fixture_handoff_snapshot_payload_bytes=%u\n",
                handoff_snapshot_payload_bytes);
    std::printf("bandwidth_fixture_handoff_snapshot_frame_bytes=%zu\n",
                handoff_snapshot_frame_bytes);
    std::printf("bandwidth_fixture_handoff_change_count=%zu\n",
                handoff_changes.size());
    std::printf("bandwidth_fixture_handoff_changes_payload_bytes=%zu\n",
                handoff_changes_payload_bytes);
    std::printf("bandwidth_fixture_handoff_changes_frame_bytes=%zu\n",
                handoff_changes_frame_bytes);
    std::printf("bandwidth_fixture_handoff_total_payload_bytes=%u\n",
                handoff_snapshot_payload_bytes +
                    static_cast<unsigned>(handoff_changes_payload_bytes));
    std::printf("bandwidth_fixture_handoff_total_frame_bytes=%zu\n",
                handoff_snapshot_frame_bytes + handoff_changes_frame_bytes);

    ObservationSessionHostState retained_host = {
        OBSERVATION_SESSION_PROTOCOL_VERSION, handoff_snapshot.window, 5, 1};
    ObservationSessionHello retained_hello = {
        OBSERVATION_SESSION_PROTOCOL_VERSION, handoff_snapshot.window,
        handoff_snapshot.window, cursor};
    ObservationSessionDecisionResult decision;
    VF_CHECK(observation_session_decide(retained_hello, retained_host,
                                        decision) == ErrorCode::SUCCESS &&
             decision.decision == ObservationSessionDecision::CHANGES);

    retained_host.first_retained_revision = 4;
    VF_CHECK(observation_session_decide(retained_hello, retained_host,
                                        decision) == ErrorCode::SUCCESS &&
             decision.decision == ObservationSessionDecision::SNAPSHOT);
    ObservationSnapshot current_snapshot;
    VF_CHECK(handoff_host.snapshot(current_snapshot) == ErrorCode::SUCCESS);
    VF_CHECK(observation_wire_encode_snapshot(current_snapshot, frame) ==
             ErrorCode::SUCCESS);
    std::uint32_t reconnect_snapshot_payload_bytes = 0;
    VF_CHECK(read_payload_size(frame, reconnect_snapshot_payload_bytes));
    VF_CHECK(reconnect_snapshot_payload_bytes == 54 && frame.size() == 82);
    VF_CHECK(handoff_changes_payload_bytes + reconnect_snapshot_payload_bytes ==
                 141 &&
             handoff_changes_frame_bytes + frame.size() == 253);
    std::printf("bandwidth_fixture_reconnect_changes_payload_bytes=%zu\n",
                handoff_changes_payload_bytes);
    std::printf("bandwidth_fixture_reconnect_changes_frame_bytes=%zu\n",
                handoff_changes_frame_bytes);
    std::printf("bandwidth_fixture_reconnect_snapshot_payload_bytes=%u\n",
                reconnect_snapshot_payload_bytes);
    std::printf("bandwidth_fixture_reconnect_snapshot_frame_bytes=%zu\n",
                frame.size());

    ObservationSessionHello boundary_hello = retained_hello;
    boundary_hello.last_revision = retained_host.first_retained_revision - 1;
    VF_CHECK(observation_session_decide(boundary_hello, retained_host,
                                        decision) == ErrorCode::SUCCESS &&
             decision.decision == ObservationSessionDecision::CHANGES);
    boundary_hello.last_revision = retained_host.first_retained_revision - 2;
    VF_CHECK(observation_session_decide(boundary_hello, retained_host,
                                        decision) == ErrorCode::SUCCESS &&
             decision.decision == ObservationSessionDecision::SNAPSHOT);

    ObservationSessionHello unsupported_version = retained_hello;
    unsupported_version.protocol_version = 2;
    VF_CHECK(observation_session_decide(unsupported_version, retained_host,
                                        decision) == ErrorCode::SUCCESS &&
             decision.decision == ObservationSessionDecision::REJECTED &&
             decision.rejection ==
                 ObservationSessionRejection::UNSUPPORTED_VERSION);
    ObservationSessionHello unavailable_window = retained_hello;
    unavailable_window.requested_window = handoff_snapshot.window + 1;
    VF_CHECK(observation_session_decide(unavailable_window, retained_host,
                                        decision) == ErrorCode::SUCCESS &&
             decision.decision == ObservationSessionDecision::REJECTED &&
             decision.rejection ==
                 ObservationSessionRejection::WINDOW_UNAVAILABLE);
    return 0;
}
