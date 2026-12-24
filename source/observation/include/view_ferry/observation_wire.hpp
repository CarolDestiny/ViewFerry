// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_WIRE_HPP_
#define VIEW_FERRY_OBSERVATION_WIRE_HPP_

#include <cstddef>
#include <cstdint>
#include <vector>
#include <view_ferry/error.hpp>
#include <view_ferry/observation.hpp>

namespace view_ferry {
    constexpr std::size_t OBSERVATION_WIRE_HEADER_SIZE = 28;
    constexpr std::uint32_t OBSERVATION_WIRE_MAX_PAYLOAD = 16u * 1024u * 1024u;

    enum class ObservationWireFrameKind : std::uint8_t;
    struct ObservationWireFrameHeader;

    ErrorCode observation_wire_decode_header(
        const std::uint8_t* bytes, std::size_t size,
        ObservationWireFrameHeader& result) noexcept;
    ErrorCode observation_wire_validate_frame(
        const std::uint8_t* bytes, std::size_t size,
        ObservationWireFrameHeader& result) noexcept;
    ErrorCode observation_wire_decode_snapshot(
        const std::uint8_t* bytes, std::size_t size,
        ObservationSnapshot& result) noexcept;
    ErrorCode observation_wire_decode_change(
        const std::uint8_t* bytes, std::size_t size,
        ObservationChange& result) noexcept;
    ErrorCode observation_wire_encode_snapshot(
        const ObservationSnapshot& snapshot,
        std::vector<std::uint8_t>& result) noexcept;
    ErrorCode observation_wire_encode_change(
        ObservationIdentity window, const ObservationChange& change,
        std::vector<std::uint8_t>& result) noexcept;
}  // namespace view_ferry

enum class view_ferry::ObservationWireFrameKind : std::uint8_t {
    SNAPSHOT = 1,
    CHANGE = 2,
};

struct view_ferry::ObservationWireFrameHeader {
    std::uint16_t version = 0;
    ObservationWireFrameKind kind = ObservationWireFrameKind::SNAPSHOT;
    std::uint8_t flags = 0;
    std::uint32_t payload_size = 0;
    ObservationIdentity window = OBSERVATION_ROOT;
    ObservationRevision revision = 0;
};

#endif  // VIEW_FERRY_OBSERVATION_WIRE_HPP_
