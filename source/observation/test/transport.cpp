// SPDX-License-Identifier: Apache-2.0

#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <utility>
#include <vector>

#include <view_ferry/observation.hpp>
#include <view_ferry/observation_transport.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    class RecordingSink final : public view_ferry::ObservationTransportSink {
    public:
        view_ferry::ErrorCode send_frame(const std::uint8_t* bytes,
                                         std::size_t size) noexcept override {
            if (next_result != view_ferry::ErrorCode::SUCCESS) {
                const auto result = next_result;
                next_result = view_ferry::ErrorCode::SUCCESS;
                return result;
            }
            try {
                frames.emplace_back(bytes, bytes + size);
            } catch (...) {
                return view_ferry::ErrorCode::OUT_OF_MEMORY;
            }
            return view_ferry::ErrorCode::SUCCESS;
        }

        view_ferry::ErrorCode next_result = view_ferry::ErrorCode::SUCCESS;
        std::vector<std::vector<std::uint8_t>> frames;
    };
}

int main() {
    using namespace view_ferry;

    ObservationHost host;
    ObservationIdentity identity = OBSERVATION_ROOT;
    ObservationChange change;
    VF_CHECK(host.attach(OBSERVATION_ROOT, "button", identity, change) ==
             ErrorCode::SUCCESS);

    ObservationTransportPublisher publisher(host);
    ObservationTransportBatch published_snapshot;
    ObservationSessionDecisionResult published_decision;
    VF_CHECK(publisher.prepare({}, published_snapshot, published_decision) ==
                 ErrorCode::SUCCESS &&
             published_decision.decision ==
                 ObservationSessionDecision::SNAPSHOT &&
             published_snapshot.frames.size() == 1 &&
             published_snapshot.window != OBSERVATION_ROOT);

    ObservationSnapshot snapshot;
    VF_CHECK(host.snapshot(snapshot) == ErrorCode::SUCCESS);
    std::vector<std::uint8_t> snapshot_frame;
    VF_CHECK(observation_wire_encode_snapshot(snapshot, snapshot_frame) ==
             ErrorCode::SUCCESS);

    ObservationTransportBatch snapshot_batch;
    snapshot_batch.decision = ObservationSessionDecision::SNAPSHOT;
    snapshot_batch.window = snapshot.window;
    snapshot_batch.frames.push_back(snapshot_frame);

    ObservationTransportConnection connection;
    VF_CHECK(connection.begin(snapshot_batch) == ErrorCode::SUCCESS);
    VF_CHECK(connection.state() ==
                 ObservationTransportConnectionState::SYNCHRONIZING &&
             connection.pending_frames() == 1);

    RecordingSink sink;
    bool complete = false;
    VF_CHECK(connection.send_next(sink, complete) == ErrorCode::SUCCESS &&
             complete && sink.frames.size() == 1 &&
             connection.state() == ObservationTransportConnectionState::LIVE &&
             connection.last_sent_revision() == snapshot.revision);
    VF_CHECK(connection.acknowledge(snapshot.revision) == ErrorCode::SUCCESS &&
             connection.last_acknowledged_revision() == snapshot.revision);
    VF_CHECK(connection.acknowledge(snapshot.revision + 1) ==
                 ErrorCode::INVALID_ARGUMENT &&
             connection.last_acknowledged_revision() == snapshot.revision);

    ObservationSessionHello change_hello;
    change_hello.requested_window = snapshot.window;
    change_hello.last_window = snapshot.window;
    change_hello.last_revision = snapshot.revision;
    VF_CHECK(host.set_property(identity, "text", "published", change) ==
             ErrorCode::SUCCESS);
    ObservationTransportBatch published_changes;
    VF_CHECK(publisher.prepare(change_hello, published_changes,
                               published_decision) == ErrorCode::SUCCESS &&
             published_decision.decision == ObservationSessionDecision::CHANGES &&
             published_changes.frames.size() == 1);
    ObservationTransportConnection published_connection;
    VF_CHECK(published_connection.begin(published_changes) ==
                 ErrorCode::SUCCESS);
    complete = false;
    VF_CHECK(published_connection.send_next(sink, complete) ==
                 ErrorCode::SUCCESS && complete);

    ObservationSessionHello current_hello = change_hello;
    current_hello.last_revision = change.revision;
    ObservationTransportBatch empty_published_changes;
    VF_CHECK(publisher.prepare(current_hello, empty_published_changes,
                               published_decision) == ErrorCode::SUCCESS &&
             published_decision.decision == ObservationSessionDecision::CHANGES &&
             empty_published_changes.frames.empty());

    ObservationSessionHello invalid_hello = current_hello;
    invalid_hello.last_revision = change.revision + 1;
    ObservationTransportBatch rejected_batch;
    VF_CHECK(publisher.prepare(invalid_hello, rejected_batch,
                               published_decision) == ErrorCode::SUCCESS &&
             published_decision.decision == ObservationSessionDecision::REJECTED &&
             published_decision.rejection ==
                 ObservationSessionRejection::INVALID_REVISION &&
             rejected_batch.frames.empty());

    VF_CHECK(host.set_property(identity, "text", "ready", change) ==
             ErrorCode::SUCCESS);
    std::vector<std::uint8_t> change_frame;
    VF_CHECK(observation_wire_encode_change(snapshot.window, change,
                                            change_frame) ==
             ErrorCode::SUCCESS);
    ObservationTransportBatch change_batch;
    change_batch.decision = ObservationSessionDecision::CHANGES;
    change_batch.window = snapshot.window;
    change_batch.frames.push_back(change_frame);
    VF_CHECK(connection.begin(change_batch) == ErrorCode::SUCCESS &&
             connection.state() ==
                 ObservationTransportConnectionState::SYNCHRONIZING);

    sink.next_result = ErrorCode::WINDOW_OPERATION_FAILED;
    complete = true;
    VF_CHECK(connection.send_next(sink, complete) ==
                 ErrorCode::WINDOW_OPERATION_FAILED &&
             complete && connection.pending_frames() == 1 &&
             connection.state() ==
                 ObservationTransportConnectionState::SYNCHRONIZING);
    complete = false;
    VF_CHECK(connection.send_next(sink, complete) == ErrorCode::SUCCESS &&
             complete && connection.pending_frames() == 0 &&
             connection.last_sent_revision() == change.revision);
    VF_CHECK(connection.acknowledge(change.revision) == ErrorCode::SUCCESS &&
             connection.acknowledge(snapshot.revision) ==
                 ErrorCode::INVALID_STATE);

    ObservationTransportBatch empty_changes = change_batch;
    empty_changes.frames.clear();
    VF_CHECK(connection.begin(empty_changes) == ErrorCode::SUCCESS &&
             connection.state() == ObservationTransportConnectionState::LIVE &&
             connection.pending_frames() == 0 &&
             connection.last_sent_revision() == change.revision &&
             connection.last_acknowledged_revision() == change.revision);
    complete = false;
    VF_CHECK(connection.send_next(sink, complete) == ErrorCode::SUCCESS &&
             complete);

    ObservationTransportBatch bad_kind = change_batch;
    bad_kind.frames[0] = snapshot_frame;
    VF_CHECK(connection.begin(bad_kind) == ErrorCode::INVALID_ARGUMENT &&
             connection.state() == ObservationTransportConnectionState::LIVE);
    ObservationTransportBatch rejected = change_batch;
    rejected.decision = ObservationSessionDecision::REJECTED;
    rejected.rejection = ObservationSessionRejection::WINDOW_UNAVAILABLE;
    rejected.frames.clear();
    VF_CHECK(connection.begin(rejected) == ErrorCode::INVALID_ARGUMENT);

    VF_CHECK(connection.close() == ErrorCode::SUCCESS &&
             connection.state() == ObservationTransportConnectionState::CLOSED &&
             connection.pending_frames() == 0 &&
             connection.close() == ErrorCode::INVALID_STATE &&
             connection.send_next(sink, complete) == ErrorCode::INVALID_STATE);
    return 0;
}
