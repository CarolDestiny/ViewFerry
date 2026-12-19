// SPDX-License-Identifier: Apache-2.0

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <view_ferry/observation_wire.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    void write_u64(std::uint8_t* bytes, std::uint64_t value) noexcept {
        for (unsigned index = 0; index != 8; ++index) {
            bytes[index] = static_cast<std::uint8_t>(value >> (index * 8));
        }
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
    return 0;
}
