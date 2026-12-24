// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/observation_transport.hpp>

int main() {
    using namespace view_ferry;

    ObservationTransportBatch batch;
    batch.window = OBSERVATION_ROOT;
    ObservationTransportBatchSummary summary;
    ObservationTransportQueuePopResult pop_result;
    std::vector<std::uint8_t> frame;
    ObservationTransportQueueSink queue(1, 0);
    if (observation_transport_summarize_batch(batch, summary) !=
            ErrorCode::SUCCESS ||
        queue.send_frame(nullptr, 0) != ErrorCode::SUCCESS ||
        queue.pop_frame(frame, pop_result) != ErrorCode::SUCCESS ||
        pop_result.status != ObservationTransportQueuePopStatus::FRAME) {
        return 1;
    }
    return 0;
}
