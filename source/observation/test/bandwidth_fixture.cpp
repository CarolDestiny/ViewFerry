// SPDX-License-Identifier: Apache-2.0

#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <vector>

#include <view_ferry/observation.hpp>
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

    std::printf("bandwidth_fixture_snapshot_payload_bytes=%u\n",
                snapshot_payload_bytes);
    std::printf("bandwidth_fixture_snapshot_frame_bytes=%zu\n",
                snapshot_frame_bytes);
    std::printf("bandwidth_fixture_property_change_payload_bytes=%u\n",
                property_change_payload_bytes);
    std::printf("bandwidth_fixture_property_change_frame_bytes=%zu\n",
                property_change_frame_bytes);
    return 0;
}
