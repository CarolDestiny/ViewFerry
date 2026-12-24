// SPDX-License-Identifier: Apache-2.0

#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <atomic>
#include <limits>
#include <thread>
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

    int check_property_filtering(bool select_control) {
        using namespace view_ferry;
        ObservationHost host;
        ObservationIdentity identity = OBSERVATION_ROOT;
        ObservationChange change;
        VF_CHECK(host.attach(OBSERVATION_ROOT, "button", identity, change) ==
                 ErrorCode::SUCCESS);
        VF_CHECK(host.set_property(identity, "text", "start", change) ==
                 ErrorCode::SUCCESS);

        ObservationSessionAccessPolicy policy;
        policy.sharing_enabled = true;
        policy.hidden_properties.push_back("private");
        if (select_control) {
            policy.visible_controls.push_back(identity);
        }

        ObservationTransportPublisher publisher(host);
        ObservationTransportBatch batch;
        ObservationSessionDecisionResult decision;
        VF_CHECK(publisher.prepare({}, policy, batch, decision) ==
                     ErrorCode::SUCCESS &&
                 decision.decision == ObservationSessionDecision::SNAPSHOT);

        ObservationSessionHello resume;
        resume.last_window = decision.window;
        resume.last_revision = decision.revision;

        VF_CHECK(host.set_property(identity, "text", "progress", change) ==
                 ErrorCode::SUCCESS);
        VF_CHECK(host.set_property(identity, "private", "local only", change) ==
                 ErrorCode::SUCCESS);
        VF_CHECK(publisher.prepare(resume, policy, batch, decision) ==
                     ErrorCode::SUCCESS &&
                 decision.decision == ObservationSessionDecision::SNAPSHOT &&
                 decision.revision == resume.last_revision + 2 &&
                 batch.frames.size() == 1);
        ObservationSnapshot snapshot;
        VF_CHECK(observation_wire_decode_snapshot(
                     batch.frames[0].data(), batch.frames[0].size(),
                     snapshot) == ErrorCode::SUCCESS &&
                 snapshot.revision == decision.revision &&
                 snapshot.controls.size() == 1 &&
                 snapshot.controls[0].properties.size() == 1 &&
                 snapshot.controls[0].properties[0].name == "text" &&
                 snapshot.controls[0].properties[0].value == "progress");

        resume.last_revision = decision.revision;
        VF_CHECK(host.set_property(identity, "text", "done", change) ==
                 ErrorCode::SUCCESS);
        VF_CHECK(publisher.prepare(resume, policy, batch, decision) ==
                     ErrorCode::SUCCESS &&
                 decision.decision == ObservationSessionDecision::CHANGES &&
                 decision.revision == resume.last_revision + 1 &&
                 batch.frames.size() == 1);
        VF_CHECK(observation_wire_decode_change(batch.frames[0].data(),
                                                batch.frames[0].size(),
                                                change) == ErrorCode::SUCCESS &&
                 change.identity == identity &&
                 change.revision == decision.revision &&
                 change.property_name == "text" &&
                 change.property_value == "done");
        return 0;
    }
}  // namespace

int main() {
    using namespace view_ferry;
    VF_CHECK(check_property_filtering(false) == 0);
    VF_CHECK(check_property_filtering(true) == 0);

    ObservationHost host;
    ObservationIdentity identity = OBSERVATION_ROOT;
    ObservationChange change;
    VF_CHECK(host.attach(OBSERVATION_ROOT, "button", identity, change) ==
             ErrorCode::SUCCESS);

    std::atomic<bool> writer_done(false);
    std::thread writer([&host, &identity, &writer_done]() {
        ObservationChange writer_change;
        for (unsigned index = 0; index != 64; ++index) {
            if (host.set_property(identity, "worker",
                                  std::to_string(index), writer_change) !=
                ErrorCode::SUCCESS) {
                break;
            }
        }
        writer_done.store(true, std::memory_order_release);
    });
    bool paired_ok = true;
    while (!writer_done.load(std::memory_order_acquire)) {
        ObservationSnapshot paired_snapshot;
        std::vector<ObservationChange> paired_changes;
        if (host.snapshot_and_changes_since(
                0, paired_snapshot, paired_changes) != ErrorCode::SUCCESS ||
            paired_changes.empty() ||
            paired_changes.back().revision != paired_snapshot.revision) {
            paired_ok = false;
            break;
        }
    }
    writer.join();
    ObservationSnapshot final_paired_snapshot;
    std::vector<ObservationChange> final_paired_changes;
    VF_CHECK(host.snapshot_and_changes_since(
                 0, final_paired_snapshot, final_paired_changes) ==
                 ErrorCode::SUCCESS &&
             paired_ok && !final_paired_changes.empty() &&
             final_paired_changes.back().revision ==
                 final_paired_snapshot.revision);
    ObservationSnapshot preserved_snapshot = final_paired_snapshot;
    std::vector<ObservationChange> preserved_changes = final_paired_changes;
    VF_CHECK(host.snapshot_and_changes_since(
                 (std::numeric_limits<ObservationRevision>::max)(),
                 final_paired_snapshot, final_paired_changes) ==
                 ErrorCode::INVALID_ARGUMENT &&
             final_paired_snapshot.revision == preserved_snapshot.revision &&
             final_paired_changes.size() == preserved_changes.size());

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
    ObservationTransportBatchSummary snapshot_summary;
    VF_CHECK(observation_transport_summarize_batch(snapshot_batch,
                                                   snapshot_summary) ==
                 ErrorCode::SUCCESS &&
             snapshot_summary.frame_count == 1 &&
             snapshot_summary.complete_frame_bytes == snapshot_frame.size() &&
             snapshot_summary.within_limits);
    ObservationTransportBatchValidationResult snapshot_validation;
    VF_CHECK(observation_transport_validate_batch(snapshot_batch,
                                                  snapshot_validation) ==
                 ErrorCode::SUCCESS && snapshot_validation.accepted &&
             snapshot_validation.reason ==
                 ObservationTransportBatchValidationReason::NONE);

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
    const auto initial_metrics = connection.metrics();
    VF_CHECK(initial_metrics.delivered_frames == 1 &&
             initial_metrics.delivered_bytes == snapshot_frame.size() &&
             initial_metrics.retried_frames == 0);
    VF_CHECK(connection.acknowledge(snapshot.revision) == ErrorCode::SUCCESS &&
             connection.last_acknowledged_revision() == snapshot.revision);
    ObservationSessionHello snapshot_resume;
    VF_CHECK(connection.make_resume_hello(snapshot_resume) ==
                 ErrorCode::SUCCESS &&
             snapshot_resume.requested_window == snapshot.window &&
             snapshot_resume.last_window == snapshot.window &&
             snapshot_resume.last_revision == snapshot.revision);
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

    const auto restricted_baseline_revision = change.revision;
    ObservationIdentity hidden_identity = OBSERVATION_ROOT;
    VF_CHECK(host.attach(OBSERVATION_ROOT, "button", hidden_identity, change) ==
             ErrorCode::SUCCESS &&
             host.set_property(hidden_identity, "text", "hidden", change) ==
                 ErrorCode::SUCCESS);
    ObservationSnapshot baseline;
    VF_CHECK(host.snapshot_at(restricted_baseline_revision, baseline) ==
                 ErrorCode::SUCCESS &&
             baseline.revision == restricted_baseline_revision &&
             baseline.controls.size() == 1 &&
             baseline.controls[0].identity == identity);
    ObservationSessionAccessPolicy restricted_policy;
    restricted_policy.sharing_enabled = true;
    restricted_policy.visible_controls.push_back(identity);
    ObservationSessionHello restricted_hello = current_hello;
    restricted_hello.last_revision = restricted_baseline_revision;
    ObservationTransportBatch restricted_batch;
    VF_CHECK(publisher.prepare(restricted_hello, restricted_policy,
                               restricted_batch, published_decision) ==
                 ErrorCode::SUCCESS &&
             published_decision.decision ==
                 ObservationSessionDecision::SNAPSHOT &&
             restricted_batch.frames.size() == 1);
    ObservationSnapshot restricted_snapshot;
    VF_CHECK(observation_wire_decode_snapshot(
                 restricted_batch.frames[0].data(),
                 restricted_batch.frames[0].size(), restricted_snapshot) ==
                 ErrorCode::SUCCESS &&
             restricted_snapshot.controls.size() == 1 &&
             restricted_snapshot.controls[0].identity == identity);
    ObservationSessionAccessPolicy disabled_policy;
    ObservationTransportBatch disabled_batch;
    VF_CHECK(publisher.prepare(restricted_hello, disabled_policy,
                               disabled_batch, published_decision) ==
                 ErrorCode::SUCCESS &&
             published_decision.decision ==
                 ObservationSessionDecision::SNAPSHOT &&
             disabled_batch.frames.size() == 1);
    ObservationSnapshot disabled_snapshot;
    VF_CHECK(observation_wire_decode_snapshot(
                 disabled_batch.frames[0].data(), disabled_batch.frames[0].size(),
                 disabled_snapshot) == ErrorCode::SUCCESS &&
             disabled_snapshot.controls.empty());

    ObservationSessionHello invalid_hello = current_hello;
    invalid_hello.last_revision = host.revision() + 1;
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
    ObservationTransportSendResult send_result;
    VF_CHECK(connection.send_next(sink, send_result) ==
                 ErrorCode::WINDOW_OPERATION_FAILED &&
             send_result.error == ErrorCode::WINDOW_OPERATION_FAILED &&
             send_result.status ==
                 ObservationTransportSendStatus::RETRY_SAME_FRAME &&
             !send_result.complete && send_result.pending_frames == 1 &&
             connection.pending_frames() == 1 &&
             connection.state() ==
                 ObservationTransportConnectionState::SYNCHRONIZING);
    VF_CHECK(connection.metrics().retried_frames == 1);
    complete = false;
    complete = false;
    VF_CHECK(connection.send_next(sink, complete) == ErrorCode::SUCCESS &&
             complete && connection.pending_frames() == 0 &&
             connection.last_sent_revision() == change.revision);
    VF_CHECK(change.revision > 0 &&
             connection.acknowledge(change.revision - 1) ==
                 ErrorCode::INVALID_ARGUMENT &&
             connection.last_acknowledged_revision() == 0);
    ObservationTransportAcknowledgeResult acknowledge_result;
    VF_CHECK(connection.acknowledge(change.revision, acknowledge_result) ==
                 ErrorCode::SUCCESS &&
             acknowledge_result.error == ErrorCode::SUCCESS &&
             acknowledge_result.advanced &&
             acknowledge_result.acknowledged_revision == change.revision &&
             connection.last_acknowledged_revision() == change.revision);
    VF_CHECK(connection.acknowledge(change.revision, acknowledge_result) ==
                 ErrorCode::SUCCESS &&
             !acknowledge_result.advanced &&
             acknowledge_result.acknowledged_revision == change.revision &&
             connection.acknowledge(snapshot.revision) ==
                 ErrorCode::INVALID_STATE);
    ObservationSessionHello acknowledged_resume;
    VF_CHECK(connection.make_resume_hello(acknowledged_resume) ==
                 ErrorCode::SUCCESS &&
             acknowledged_resume.last_revision == change.revision);

    ObservationTransportBatch empty_changes = change_batch;
    empty_changes.frames.clear();
    VF_CHECK(connection.begin(empty_changes) == ErrorCode::SUCCESS &&
             connection.state() == ObservationTransportConnectionState::LIVE &&
             connection.pending_frames() == 0 &&
             connection.last_sent_revision() == 0 &&
             connection.last_acknowledged_revision() == 0);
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
    ObservationTransportBatch oversized_batch = change_batch;
    oversized_batch.frames.resize(OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES + 1);
    ObservationTransportBatchSummary oversized_summary;
    VF_CHECK(observation_transport_summarize_batch(oversized_batch,
                                                   oversized_summary) ==
                 ErrorCode::SUCCESS &&
             oversized_summary.frame_count ==
                 OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES + 1 &&
             !oversized_summary.within_limits);
    ObservationTransportBatchValidationResult oversized_validation;
    VF_CHECK(observation_transport_validate_batch(oversized_batch,
                                                  oversized_validation) ==
                 ErrorCode::INVALID_ARGUMENT &&
             !oversized_validation.accepted &&
             oversized_validation.reason ==
                 ObservationTransportBatchValidationReason::TOO_MANY_FRAMES);
    VF_CHECK(connection.begin(oversized_batch) == ErrorCode::INVALID_ARGUMENT &&
             connection.state() == ObservationTransportConnectionState::LIVE);
    VF_CHECK(connection.metrics().rejected_batches >= 3);

    ObservationTransportPublisher reconnect_publisher(host);
    ObservationTransportBatch reconnect_batch;
    VF_CHECK(reconnect_publisher.prepare(acknowledged_resume,
                                         reconnect_batch,
                                         published_decision) ==
                 ErrorCode::SUCCESS &&
             published_decision.decision == ObservationSessionDecision::CHANGES &&
             reconnect_batch.frames.empty());
    VF_CHECK(host.set_property(identity, "text", "after", change) ==
             ErrorCode::SUCCESS);
    VF_CHECK(reconnect_publisher.prepare(acknowledged_resume, reconnect_batch,
                                         published_decision) ==
                 ErrorCode::SUCCESS &&
             published_decision.decision == ObservationSessionDecision::CHANGES &&
             reconnect_batch.frames.size() == 1);
    ObservationWireFrameHeader reconnect_header;
    VF_CHECK(observation_wire_decode_header(
                 reconnect_batch.frames[0].data(),
                 reconnect_batch.frames[0].size(), reconnect_header) ==
                 ErrorCode::SUCCESS &&
             reconnect_header.revision > acknowledged_resume.last_revision);

    VF_CHECK(connection.close() == ErrorCode::SUCCESS &&
             connection.state() == ObservationTransportConnectionState::CLOSED &&
             connection.pending_frames() == 0 &&
             connection.close() == ErrorCode::INVALID_STATE &&
             connection.send_next(sink, send_result) == ErrorCode::INVALID_STATE &&
             send_result.status ==
                 ObservationTransportSendStatus::RECONNECT_REQUIRED);

    ObservationHost invalid_host;
    ObservationIdentity invalid_identity = OBSERVATION_ROOT;
    ObservationChange invalid_change;
    VF_CHECK(invalid_host.attach(OBSERVATION_ROOT, "button",
                                 invalid_identity, invalid_change) ==
             ErrorCode::SUCCESS);
    const std::string invalid_utf8(1, static_cast<char>(0xff));
    VF_CHECK(invalid_host.set_property(invalid_identity, "text", invalid_utf8,
                                       invalid_change) == ErrorCode::SUCCESS);
    ObservationTransportPublisher invalid_publisher(invalid_host);
    ObservationTransportBatch preserved_batch;
    preserved_batch.decision = ObservationSessionDecision::CHANGES;
    preserved_batch.window = 123;
    preserved_batch.frames.push_back({1, 2, 3});
    const auto original_batch = preserved_batch;
    ObservationSessionDecisionResult preserved_decision;
    preserved_decision.decision = ObservationSessionDecision::CHANGES;
    preserved_decision.rejection = ObservationSessionRejection::NONE;
    preserved_decision.window = 456;
    preserved_decision.revision = 789;
    const auto original_decision = preserved_decision;
    VF_CHECK(invalid_publisher.prepare({}, preserved_batch,
                                       preserved_decision) ==
                 ErrorCode::INVALID_ARGUMENT &&
             preserved_batch.decision == original_batch.decision &&
             preserved_batch.rejection == original_batch.rejection &&
             preserved_batch.window == original_batch.window &&
             preserved_batch.frames == original_batch.frames &&
             preserved_decision.decision == original_decision.decision &&
             preserved_decision.rejection == original_decision.rejection &&
             preserved_decision.window == original_decision.window &&
             preserved_decision.revision == original_decision.revision);

    ObservationHost large_host;
    ObservationIdentity large_identity = OBSERVATION_ROOT;
    ObservationChange large_change;
    VF_CHECK(large_host.attach(OBSERVATION_ROOT, "button", large_identity,
                               large_change) == ErrorCode::SUCCESS);
    for (std::size_t index = 0;
         index != OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES + 1; ++index) {
        VF_CHECK(large_host.set_property(large_identity, "value",
                                         std::to_string(index), large_change) ==
                 ErrorCode::SUCCESS);
    }
    ObservationSnapshot large_snapshot;
    VF_CHECK(large_host.snapshot(large_snapshot) == ErrorCode::SUCCESS);
    ObservationSessionHello large_hello;
    large_hello.requested_window = large_snapshot.window;
    large_hello.last_window = large_snapshot.window;
    large_hello.last_revision = 1;
    ObservationTransportPublisher large_publisher(large_host);
    ObservationTransportBatch large_batch;
    ObservationSessionDecisionResult large_decision;
    VF_CHECK(large_publisher.prepare(large_hello, large_batch,
                                     large_decision) ==
                 ErrorCode::INVALID_ARGUMENT &&
             large_batch.frames.empty() &&
             large_decision.decision == ObservationSessionDecision::REJECTED);

    ObservationHost frame_host;
    ObservationIdentity frame_identity = OBSERVATION_ROOT;
    ObservationChange first_frame_change;
    ObservationChange second_frame_change;
    VF_CHECK(frame_host.attach(OBSERVATION_ROOT, "button", frame_identity,
                               first_frame_change) == ErrorCode::SUCCESS &&
             frame_host.set_property(frame_identity, "text", "first",
                                     first_frame_change) == ErrorCode::SUCCESS &&
             frame_host.set_property(frame_identity, "text", "second",
                                     second_frame_change) == ErrorCode::SUCCESS);
    ObservationSnapshot frame_snapshot;
    VF_CHECK(frame_host.snapshot(frame_snapshot) == ErrorCode::SUCCESS);
    std::vector<std::uint8_t> first_frame;
    std::vector<std::uint8_t> second_frame;
    VF_CHECK(observation_wire_encode_change(frame_snapshot.window,
                                            first_frame_change, first_frame) ==
                 ErrorCode::SUCCESS &&
             observation_wire_encode_change(frame_snapshot.window,
                                            second_frame_change,
                                            second_frame) == ErrorCode::SUCCESS);
    ObservationTransportBatch frame_batch;
    frame_batch.decision = ObservationSessionDecision::CHANGES;
    frame_batch.window = frame_snapshot.window;
    frame_batch.frames.push_back(first_frame);
    frame_batch.frames.push_back(second_frame);
    ObservationTransportConnection frame_connection;
    RecordingSink frame_sink;
    VF_CHECK(frame_connection.begin(frame_batch) == ErrorCode::SUCCESS);
    ObservationTransportSendResult first_send;
    ObservationTransportSendResult second_send;
    VF_CHECK(frame_connection.send_next(frame_sink, first_send) ==
                 ErrorCode::SUCCESS &&
             first_send.status == ObservationTransportSendStatus::DELIVERED &&
             !first_send.complete && frame_sink.frames.size() == 1 &&
             frame_sink.frames[0] == first_frame);
    VF_CHECK(frame_connection.send_next(frame_sink, second_send) ==
                 ErrorCode::SUCCESS &&
             second_send.status == ObservationTransportSendStatus::COMPLETE &&
             second_send.complete && frame_sink.frames.size() == 2 &&
             frame_sink.frames[1] == second_frame);

    ObservationTransportQueueSink queue_sink(2, first_frame.size() +
                                                    second_frame.size());
    ObservationTransportConnection queue_connection;
    VF_CHECK(queue_connection.begin(frame_batch) == ErrorCode::SUCCESS);
    ObservationTransportSendResult queue_first_send;
    ObservationTransportSendResult queue_second_send;
    VF_CHECK(queue_connection.send_next(queue_sink, queue_first_send) ==
                 ErrorCode::SUCCESS &&
             queue_sink.pending_frames() == 1 &&
             queue_sink.pending_bytes() == first_frame.size());
    std::vector<std::uint8_t> queued_frame;
    VF_CHECK(queue_sink.pop_frame(queued_frame) == ErrorCode::SUCCESS &&
             queued_frame == first_frame && queue_sink.pending_frames() == 0);
    ObservationTransportQueuePopResult queue_pop;
    queued_frame = {9, 9};
    VF_CHECK(queue_sink.pop_frame(queued_frame, queue_pop) ==
                 ErrorCode::INVALID_STATE &&
             queue_pop.error == ErrorCode::INVALID_STATE &&
             queue_pop.status == ObservationTransportQueuePopStatus::EMPTY &&
             queued_frame == std::vector<std::uint8_t>({9, 9}));
    VF_CHECK(queue_connection.send_next(queue_sink, queue_second_send) ==
                 ErrorCode::SUCCESS && queue_second_send.complete &&
             queue_sink.pending_frames() == 1);
    VF_CHECK(queue_sink.pop_frame(queued_frame) == ErrorCode::SUCCESS &&
             queued_frame == second_frame && queue_sink.pending_bytes() == 0 &&
             queue_sink.pop_frame(queued_frame) == ErrorCode::INVALID_STATE);
    VF_CHECK(queue_sink.close() == ErrorCode::SUCCESS &&
             queue_sink.is_closed() &&
             queue_sink.close() == ErrorCode::INVALID_STATE &&
             queue_sink.send_frame(first_frame.data(), first_frame.size()) ==
                 ErrorCode::INVALID_STATE);
    queued_frame = {7};
    VF_CHECK(queue_sink.pop_frame(queued_frame, queue_pop) ==
                 ErrorCode::INVALID_STATE &&
             queue_pop.status == ObservationTransportQueuePopStatus::CLOSED &&
             queued_frame == std::vector<std::uint8_t>({7}));

    for (unsigned round = 0; round != 128; ++round) {
        ObservationTransportQueueSink close_race_sink(1, 1);
        std::atomic<unsigned> ready(0);
        std::atomic<bool> go(false);
        ErrorCode producer_result = ErrorCode::INVALID_STATE;
        ErrorCode closer_result = ErrorCode::INVALID_STATE;
        const std::uint8_t race_byte = static_cast<std::uint8_t>(round);
        std::thread race_producer([&close_race_sink, &ready, &go,
                                   &producer_result, &race_byte]() {
            ready.fetch_add(1, std::memory_order_release);
            while (!go.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }
            producer_result = close_race_sink.send_frame(&race_byte, 1);
        });
        std::thread race_closer([&close_race_sink, &ready, &go,
                                &closer_result]() {
            ready.fetch_add(1, std::memory_order_release);
            while (!go.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }
            closer_result = close_race_sink.close();
        });
        while (ready.load(std::memory_order_acquire) != 2) {
            std::this_thread::yield();
        }
        go.store(true, std::memory_order_release);
        race_producer.join();
        race_closer.join();
        VF_CHECK(closer_result == ErrorCode::SUCCESS);
        if (producer_result == ErrorCode::SUCCESS) {
            VF_CHECK(close_race_sink.pending_frames() == 1 &&
                     close_race_sink.pop_frame(queued_frame) ==
                         ErrorCode::SUCCESS &&
                     queued_frame == std::vector<std::uint8_t>(1, race_byte));
        } else {
            VF_CHECK(producer_result == ErrorCode::INVALID_STATE &&
                     close_race_sink.pending_frames() == 0);
        }
        VF_CHECK(close_race_sink.pop_frame(queued_frame, queue_pop) ==
                     ErrorCode::INVALID_STATE &&
                 queue_pop.status == ObservationTransportQueuePopStatus::CLOSED);
    }

    ObservationTransportQueueSink closed_sink(1, first_frame.size());
    VF_CHECK(closed_sink.send_frame(first_frame.data(), first_frame.size()) ==
                 ErrorCode::SUCCESS &&
             closed_sink.close() == ErrorCode::SUCCESS);
    ObservationTransportConnection closed_connection;
    VF_CHECK(closed_connection.begin(frame_batch) == ErrorCode::SUCCESS);
    ObservationTransportSendResult closed_send;
    VF_CHECK(closed_connection.send_next(closed_sink, closed_send) ==
                 ErrorCode::INVALID_STATE &&
             closed_send.status ==
                 ObservationTransportSendStatus::RETRY_SAME_FRAME &&
             closed_send.pending_frames == 2 &&
             closed_connection.pending_frames() == 2);
    VF_CHECK(closed_sink.pop_frame(queued_frame) == ErrorCode::SUCCESS &&
             queued_frame == first_frame &&
             closed_sink.pop_frame(queued_frame) == ErrorCode::INVALID_STATE);
    ObservationTransportQueueSink retry_sink(2, first_frame.size() +
                                                     second_frame.size());
    VF_CHECK(closed_connection.send_next(retry_sink, closed_send) ==
                 ErrorCode::SUCCESS &&
             closed_send.status == ObservationTransportSendStatus::DELIVERED &&
             closed_send.pending_frames == 1 &&
             closed_connection.send_next(retry_sink, closed_send) ==
                 ErrorCode::SUCCESS && closed_send.complete &&
             closed_connection.pending_frames() == 0);
    VF_CHECK(retry_sink.pop_frame(queued_frame) == ErrorCode::SUCCESS &&
             queued_frame == first_frame &&
             retry_sink.pop_frame(queued_frame) == ErrorCode::SUCCESS &&
             queued_frame == second_frame);

    ObservationTransportQueueSink full_sink(1, first_frame.size());
    VF_CHECK(full_sink.send_frame(first_frame.data(), first_frame.size()) ==
                 ErrorCode::SUCCESS &&
             full_sink.send_frame(second_frame.data(), second_frame.size()) ==
                 ErrorCode::INVALID_ARGUMENT && full_sink.pending_frames() == 1);

    const std::size_t pressure_bytes =
        first_frame.size() > second_frame.size() ? first_frame.size()
                                                 : second_frame.size();
    ObservationTransportQueueSink pressure_sink(1, pressure_bytes);
    ObservationTransportConnection pressure_connection;
    VF_CHECK(pressure_connection.begin(frame_batch) == ErrorCode::SUCCESS);
    ObservationTransportSendResult pressure_send;
    VF_CHECK(pressure_connection.send_next(pressure_sink, pressure_send) ==
                 ErrorCode::SUCCESS && pressure_send.pending_frames == 1 &&
             pressure_sink.pending_frames() == 1);
    VF_CHECK(pressure_connection.send_next(pressure_sink, pressure_send) ==
                 ErrorCode::INVALID_ARGUMENT &&
             pressure_send.status ==
                 ObservationTransportSendStatus::RETRY_SAME_FRAME &&
             pressure_send.pending_frames == 1 &&
             pressure_connection.pending_frames() == 1 &&
             pressure_connection.metrics().retried_frames == 1);
    VF_CHECK(pressure_sink.pop_frame(queued_frame) == ErrorCode::SUCCESS &&
             queued_frame == first_frame && pressure_sink.pending_frames() == 0);
    VF_CHECK(pressure_connection.send_next(pressure_sink, pressure_send) ==
                 ErrorCode::SUCCESS && pressure_send.complete &&
             pressure_connection.pending_frames() == 0 &&
             pressure_sink.pop_frame(queued_frame) == ErrorCode::SUCCESS &&
             queued_frame == second_frame);

    ObservationTransportQueueSink zero_sink(2, 0);
    VF_CHECK(zero_sink.send_frame(nullptr, 0) == ErrorCode::SUCCESS &&
             zero_sink.send_frame(nullptr, 0) == ErrorCode::SUCCESS &&
             zero_sink.pending_frames() == 2 && zero_sink.pending_bytes() == 0 &&
             zero_sink.send_frame(nullptr, 0) == ErrorCode::INVALID_ARGUMENT);
    queued_frame = {4, 5};
    VF_CHECK(zero_sink.pop_frame(queued_frame, queue_pop) == ErrorCode::SUCCESS &&
             queue_pop.status == ObservationTransportQueuePopStatus::FRAME &&
             queued_frame.empty() && zero_sink.pending_frames() == 1 &&
             zero_sink.pending_bytes() == 0);
    VF_CHECK(zero_sink.close() == ErrorCode::SUCCESS &&
             zero_sink.pop_frame(queued_frame, queue_pop) == ErrorCode::SUCCESS &&
             queue_pop.status == ObservationTransportQueuePopStatus::FRAME &&
             queued_frame.empty() && zero_sink.pending_frames() == 0 &&
             zero_sink.pop_frame(queued_frame, queue_pop) ==
                 ErrorCode::INVALID_STATE &&
             queue_pop.status == ObservationTransportQueuePopStatus::CLOSED);

    ObservationTransportQueueSink concurrent_sink(8, 8);
    std::atomic<bool> producer_done(false);
    std::atomic<bool> concurrent_failure(false);
    std::vector<std::uint8_t> consumed;
    std::thread producer([&concurrent_sink, &producer_done,
                          &concurrent_failure]() {
        for (unsigned index = 0; index != 256; ++index) {
            const std::uint8_t byte = static_cast<std::uint8_t>(index);
            for (;;) {
                const auto result = concurrent_sink.send_frame(&byte, 1);
                if (result == ErrorCode::SUCCESS) {
                    break;
                }
                if (result != ErrorCode::INVALID_ARGUMENT) {
                    concurrent_failure.store(true, std::memory_order_release);
                    producer_done.store(true, std::memory_order_release);
                    return;
                }
                std::this_thread::yield();
            }
        }
        producer_done.store(true, std::memory_order_release);
    });
    std::thread consumer([&concurrent_sink, &producer_done,
                          &concurrent_failure, &consumed]() {
        while (!producer_done.load(std::memory_order_acquire) ||
               concurrent_sink.pending_frames() != 0) {
            std::vector<std::uint8_t> frame;
            const auto result = concurrent_sink.pop_frame(frame);
            if (result == ErrorCode::SUCCESS) {
                if (frame.size() != 1) {
                    concurrent_failure.store(true, std::memory_order_release);
                    return;
                }
                consumed.push_back(frame[0]);
            } else if (result != ErrorCode::INVALID_STATE) {
                concurrent_failure.store(true, std::memory_order_release);
                return;
            } else {
                std::this_thread::yield();
            }
        }
    });
    producer.join();
    consumer.join();
    VF_CHECK(!concurrent_failure.load(std::memory_order_acquire) &&
             consumed.size() == 256 && concurrent_sink.pending_frames() == 0 &&
             concurrent_sink.pending_bytes() == 0);
    for (std::size_t index = 0; index != consumed.size(); ++index) {
        VF_CHECK(consumed[index] == static_cast<std::uint8_t>(index));
    }
    return 0;
}
