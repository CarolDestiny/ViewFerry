// SPDX-License-Identifier: Apache-2.0

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include <view_ferry/observation_transport.hpp>

namespace {
    using namespace view_ferry;
    using Clock = std::chrono::steady_clock;

    bool prepare_and_deliver(const ObservationTransportPublisher& publisher,
                             const ObservationSessionHello& hello,
                             long long& elapsed_microseconds,
                             std::size_t& frame_count) noexcept {
        ObservationTransportBatch batch;
        ObservationSessionDecisionResult decision;
        ObservationTransportQueueSink sink;
        const auto start = Clock::now();
        if (publisher.prepare(hello, batch, decision) != ErrorCode::SUCCESS ||
            decision.decision == ObservationSessionDecision::REJECTED) {
            return false;
        }
        ObservationTransportConnection connection;
        if (connection.begin(batch) != ErrorCode::SUCCESS) {
            return false;
        }
        ObservationTransportSendResult send_result;
        while (!send_result.complete) {
            if (connection.send_next(sink, send_result) != ErrorCode::SUCCESS) {
                return false;
            }
        }
        frame_count = 0;
        while (sink.pending_frames() != 0) {
            std::vector<std::uint8_t> frame;
            if (sink.pop_frame(frame) != ErrorCode::SUCCESS) {
                return false;
            }
            ++frame_count;
        }
        elapsed_microseconds = std::chrono::duration_cast<
            std::chrono::microseconds>(Clock::now() - start)
                                   .count();
        return true;
    }
}

int main() {
    using namespace view_ferry;

    ObservationHost host;
    ObservationIdentity button = OBSERVATION_ROOT;
    ObservationChange change;
    if (host.attach(OBSERVATION_ROOT, "button", button, change) !=
            ErrorCode::SUCCESS ||
        host.set_property(button, "text", "Start", change) !=
            ErrorCode::SUCCESS) {
        return 1;
    }

    ObservationSnapshot baseline;
    if (host.snapshot(baseline) != ErrorCode::SUCCESS) {
        return 1;
    }
    ObservationTransportPublisher publisher(host);
    ObservationSessionHello hello;
    long long initial_microseconds = 0;
    std::size_t initial_frames = 0;
    if (!prepare_and_deliver(publisher, hello, initial_microseconds,
                             initial_frames)) {
        return 1;
    }

    ObservationTransportConnection idle_connection;
    ObservationTransportBatch idle_batch;
    ObservationSessionDecisionResult idle_decision;
    if (publisher.prepare(hello, idle_batch, idle_decision) !=
            ErrorCode::SUCCESS ||
        idle_connection.begin(idle_batch) != ErrorCode::SUCCESS) {
        return 1;
    }
    ObservationTransportQueueSink idle_sink;
    ObservationTransportSendResult idle_send;
    while (!idle_send.complete) {
        if (idle_connection.send_next(idle_sink, idle_send) !=
            ErrorCode::SUCCESS) {
            return 1;
        }
    }
    const auto idle_start = Clock::now();
    for (unsigned index = 0; index != 1000; ++index) {
        if (idle_connection.send_next(idle_sink, idle_send) !=
            ErrorCode::SUCCESS || !idle_send.complete) {
            return 1;
        }
    }
    const auto idle_microseconds = std::chrono::duration_cast<
        std::chrono::microseconds>(Clock::now() - idle_start)
                                       .count();

    ObservationSessionHello incremental;
    incremental.last_window = baseline.window;
    incremental.last_revision = baseline.revision;
    if (host.set_property(button, "text", "Edited", change) !=
        ErrorCode::SUCCESS) {
        return 1;
    }
    long long edit_microseconds = 0;
    std::size_t edit_frames = 0;
    if (!prepare_and_deliver(publisher, incremental, edit_microseconds,
                             edit_frames)) {
        return 1;
    }

    const auto progress_start = Clock::now();
    for (unsigned index = 0; index != 32; ++index) {
        if (host.set_property(button, "text", "Progress " +
                                             std::to_string(index),
                              change) != ErrorCode::SUCCESS) {
            return 1;
        }
        incremental.last_revision = change.revision - 1;
        long long ignored_microseconds = 0;
        std::size_t ignored_frames = 0;
        if (!prepare_and_deliver(publisher, incremental, ignored_microseconds,
                                 ignored_frames)) {
            return 1;
        }
    }
    const auto progress_microseconds = std::chrono::duration_cast<
        std::chrono::microseconds>(Clock::now() - progress_start)
                                          .count();

    ObservationSessionHello reconnect = incremental;
    reconnect.last_revision = host.revision() - 1;
    long long reconnect_microseconds = 0;
    std::size_t reconnect_frames = 0;
    if (!prepare_and_deliver(publisher, reconnect, reconnect_microseconds,
                             reconnect_frames)) {
        return 1;
    }

    std::printf("initial_connection_us=%lld frames=%zu\n", initial_microseconds,
                initial_frames);
    std::printf("idle_1000_calls_us=%lld\n",
                static_cast<long long>(idle_microseconds));
    std::printf("one_line_edit_us=%lld frames=%zu\n", edit_microseconds,
                edit_frames);
    std::printf("continuous_progress_32_us=%lld\n",
                static_cast<long long>(progress_microseconds));
    std::printf("reconnection_us=%lld frames=%zu\n", reconnect_microseconds,
                reconnect_frames);
    return 0;
}
