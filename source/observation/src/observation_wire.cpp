// SPDX-License-Identifier: Apache-2.0

#include <limits>

#include <view_ferry/observation_wire.hpp>

namespace view_ferry {
    namespace {
        std::uint16_t read_u16(const std::uint8_t* bytes) noexcept {
            return static_cast<std::uint16_t>(bytes[0]) |
                   static_cast<std::uint16_t>(bytes[1]) << 8;
        }

        std::uint32_t read_u32(const std::uint8_t* bytes) noexcept {
            return static_cast<std::uint32_t>(bytes[0]) |
                   static_cast<std::uint32_t>(bytes[1]) << 8 |
                   static_cast<std::uint32_t>(bytes[2]) << 16 |
                   static_cast<std::uint32_t>(bytes[3]) << 24;
        }

        std::uint64_t read_u64(const std::uint8_t* bytes) noexcept {
            std::uint64_t value = 0;
            for (unsigned index = 0; index != 8; ++index) {
                value |= static_cast<std::uint64_t>(bytes[index])
                         << (index * 8);
            }
            return value;
        }

        bool valid_kind(std::uint8_t value) noexcept {
            return value == static_cast<std::uint8_t>(
                                ObservationWireFrameKind::SNAPSHOT) ||
                   value == static_cast<std::uint8_t>(
                                ObservationWireFrameKind::CHANGE);
        }
    }  // namespace

    ErrorCode observation_wire_decode_header(
        const std::uint8_t* bytes, std::size_t size,
        ObservationWireFrameHeader& result) noexcept {
        if (!bytes || size < OBSERVATION_WIRE_HEADER_SIZE ||
            bytes[0] != 'V' || bytes[1] != 'F' || bytes[2] != 'O' ||
            bytes[3] != 'B') {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const auto version = read_u16(bytes + 4);
        const auto kind = bytes[6];
        const auto flags = bytes[7];
        const auto payload_size = read_u32(bytes + 8);
        if (version != 1 || !valid_kind(kind) || flags != 0 ||
            payload_size > OBSERVATION_WIRE_MAX_PAYLOAD) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        ObservationWireFrameHeader next;
        next.version = version;
        next.kind = static_cast<ObservationWireFrameKind>(kind);
        next.flags = flags;
        next.payload_size = payload_size;
        next.window = read_u64(bytes + 12);
        next.revision = read_u64(bytes + 20);
        if (next.window == OBSERVATION_ROOT) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        result = next;
        return ErrorCode::SUCCESS;
    }

    ErrorCode observation_wire_validate_frame(
        const std::uint8_t* bytes, std::size_t size,
        ObservationWireFrameHeader& result) noexcept {
        ObservationWireFrameHeader next;
        const auto decoded = observation_wire_decode_header(bytes, size, next);
        if (decoded != ErrorCode::SUCCESS) {
            return decoded;
        }
        if (next.payload_size >
            (std::numeric_limits<std::size_t>::max)() -
                OBSERVATION_WIRE_HEADER_SIZE ||
            size < OBSERVATION_WIRE_HEADER_SIZE + next.payload_size) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        result = next;
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
