// SPDX-License-Identifier: Apache-2.0

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <string>
#include <vector>
#include <view_ferry/observation_wire.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    void write_u32(std::uint8_t* bytes, std::uint32_t value) noexcept {
        for (unsigned index = 0; index != 4; ++index) {
            bytes[index] = static_cast<std::uint8_t>(value >> (index * 8));
        }
    }

    void write_u64(std::uint8_t* bytes, std::uint64_t value) noexcept {
        for (unsigned index = 0; index != 8; ++index) {
            bytes[index] = static_cast<std::uint8_t>(value >> (index * 8));
        }
    }

    void append_u32(std::vector<std::uint8_t>& bytes,
                    std::uint32_t value) {
        const auto offset = bytes.size();
        bytes.resize(offset + 4);
        write_u32(bytes.data() + offset, value);
    }

    void append_u64(std::vector<std::uint8_t>& bytes,
                    std::uint64_t value) {
        const auto offset = bytes.size();
        bytes.resize(offset + 8);
        write_u64(bytes.data() + offset, value);
    }

    void append_string(std::vector<std::uint8_t>& bytes,
                       const std::string& value) {
        append_u32(bytes, static_cast<std::uint32_t>(value.size()));
        bytes.insert(bytes.end(), value.begin(), value.end());
    }

    std::vector<std::uint8_t> make_frame(
        view_ferry::ObservationWireFrameKind kind,
        const std::vector<std::uint8_t>& payload, std::uint64_t window,
        std::uint64_t revision) {
        std::vector<std::uint8_t> frame(
            view_ferry::OBSERVATION_WIRE_HEADER_SIZE + payload.size());
        frame[0] = 'V';
        frame[1] = 'F';
        frame[2] = 'O';
        frame[3] = 'B';
        frame[4] = 1;
        frame[6] = static_cast<std::uint8_t>(kind);
        write_u32(frame.data() + 8,
                  static_cast<std::uint32_t>(payload.size()));
        write_u64(frame.data() + 12, window);
        write_u64(frame.data() + 20, revision);
        std::copy(payload.begin(), payload.end(),
                  frame.begin() + view_ferry::OBSERVATION_WIRE_HEADER_SIZE);
        return frame;
    }
}

int main() {
    using namespace view_ferry;
    std::uint8_t frame[OBSERVATION_WIRE_HEADER_SIZE + 3] = {
        'V', 'F', 'O', 'B', 1, 0,
        static_cast<std::uint8_t>(ObservationWireFrameKind::CHANGE), 0,
        3, 0, 0, 0};
    write_u64(frame + 12, 7);
    write_u64(frame + 20, 11);
    frame[28] = 1;
    frame[29] = 2;
    frame[30] = 3;

    ObservationWireFrameHeader header;
    VF_CHECK(observation_wire_decode_header(frame, sizeof(frame), header) ==
                 ErrorCode::SUCCESS &&
             header.version == 1 &&
             header.kind == ObservationWireFrameKind::CHANGE &&
             header.payload_size == 3 && header.window == 7 &&
             header.revision == 11);
    VF_CHECK(observation_wire_validate_frame(frame, sizeof(frame), header) ==
             ErrorCode::SUCCESS);

    const auto previous = header;
    frame[7] = 1;
    VF_CHECK(observation_wire_decode_header(frame, sizeof(frame), header) ==
                 ErrorCode::INVALID_ARGUMENT &&
             header.version == previous.version &&
             header.revision == previous.revision);
    frame[7] = 0;
    VF_CHECK(observation_wire_validate_frame(frame, 29, header) ==
                 ErrorCode::INVALID_ARGUMENT &&
             header.version == previous.version &&
             header.revision == previous.revision);
    frame[0] = 'X';
    VF_CHECK(observation_wire_decode_header(frame, sizeof(frame), header) ==
             ErrorCode::INVALID_ARGUMENT);

    std::vector<std::uint8_t> snapshot_payload;
    append_u32(snapshot_payload, 1);
    append_u64(snapshot_payload, 1);
    append_u64(snapshot_payload, OBSERVATION_ROOT);
    append_string(snapshot_payload, "button");
    append_u32(snapshot_payload, 1);
    append_string(snapshot_payload, "text");
    append_string(snapshot_payload, "Save");
    const auto snapshot_frame = make_frame(
        ObservationWireFrameKind::SNAPSHOT, snapshot_payload, 1, 4);
    ObservationSnapshot snapshot;
    VF_CHECK(observation_wire_decode_snapshot(
                 snapshot_frame.data(), snapshot_frame.size(), snapshot) ==
                 ErrorCode::SUCCESS &&
             snapshot.window == 1 && snapshot.revision == 4 &&
             snapshot.controls.size() == 1 &&
             snapshot.controls[0].type == "button" &&
             snapshot.controls[0].properties[0].value == "Save");

    std::vector<std::uint8_t> change_payload;
    change_payload.push_back(static_cast<std::uint8_t>(
        ObservationChangeKind::ACTION));
    append_u64(change_payload, 1);
    append_string(change_payload, "click");
    const auto change_frame = make_frame(
        ObservationWireFrameKind::CHANGE, change_payload, 1, 5);
    ObservationChange change;
    VF_CHECK(observation_wire_decode_change(change_frame.data(),
                                            change_frame.size(), change) ==
                 ErrorCode::SUCCESS &&
             change.revision == 5 && change.identity == 1 &&
             change.window == 1 &&
             change.kind == ObservationChangeKind::ACTION &&
             change.action == "click");

    std::vector<std::uint8_t> encoded;
    VF_CHECK(observation_wire_encode_snapshot(snapshot, encoded) ==
                 ErrorCode::SUCCESS);
    ObservationSnapshot round_trip_snapshot;
    VF_CHECK(observation_wire_decode_snapshot(
                 encoded.data(), encoded.size(), round_trip_snapshot) ==
                 ErrorCode::SUCCESS &&
             round_trip_snapshot.window == snapshot.window &&
             round_trip_snapshot.revision == snapshot.revision &&
             round_trip_snapshot.controls.size() == 1 &&
             round_trip_snapshot.controls[0].properties[0].value == "Save");
    VF_CHECK(observation_wire_encode_change(1, change, encoded) ==
                 ErrorCode::SUCCESS);
    ObservationChange round_trip_change;
    VF_CHECK(observation_wire_decode_change(encoded.data(), encoded.size(),
                                            round_trip_change) ==
                 ErrorCode::SUCCESS &&
             round_trip_change.revision == change.revision &&
             round_trip_change.identity == change.identity &&
             round_trip_change.action == "click");
    return 0;
}
