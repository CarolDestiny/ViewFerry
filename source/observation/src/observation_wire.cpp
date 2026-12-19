// SPDX-License-Identifier: Apache-2.0

#include <limits>
#include <string>
#include <utility>
#include <vector>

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

        bool valid_utf8(const std::string& text) noexcept {
            unsigned remaining = 0;
            unsigned low = 0x80;
            unsigned high = 0xbf;
            for (unsigned char byte : text) {
                if (remaining) {
                    if (byte < low || byte > high) {
                        return false;
                    }
                    --remaining;
                    low = 0x80;
                    high = 0xbf;
                } else if (byte < 0x80) {
                    continue;
                } else if (byte < 0xc2 || byte > 0xf4) {
                    return false;
                } else {
                    remaining = byte < 0xe0 ? 1 : byte < 0xf0 ? 2 : 3;
                    low = byte == 0xe0 ? 0xa0 : byte == 0xf0 ? 0x90 : 0x80;
                    high = byte == 0xed ? 0x9f : byte == 0xf4 ? 0x8f : 0xbf;
                }
            }
            return remaining == 0;
        }

        std::uint32_t read_u32_value(const std::uint8_t* bytes) noexcept;
        std::uint64_t read_u64_value(const std::uint8_t* bytes) noexcept;

        struct Reader {
            Reader(const std::uint8_t* bytes, std::size_t size) noexcept
                : bytes(bytes), size(size) {}

            bool read_u8(std::uint8_t& result) noexcept {
                if (offset >= size) {
                    return false;
                }
                result = bytes[offset++];
                return true;
            }

            bool read_u32(std::uint32_t& result) noexcept {
                if (size - offset < 4) {
                    return false;
                }
                result = read_u32_value(bytes + offset);
                offset += 4;
                return true;
            }

            bool read_u64(std::uint64_t& result) noexcept {
                if (size - offset < 8) {
                    return false;
                }
                result = read_u64_value(bytes + offset);
                offset += 8;
                return true;
            }

            bool read_string(std::string& result) noexcept {
                std::uint32_t length = 0;
                if (!read_u32(length) || size - offset < length) {
                    return false;
                }
                try {
                    result.assign(reinterpret_cast<const char*>(bytes + offset),
                                  length);
                } catch (...) {
                    return false;
                }
                offset += length;
                return valid_utf8(result);
            }

            bool empty() const noexcept { return offset == size; }

            const std::uint8_t* bytes;
            std::size_t size;
            std::size_t offset = 0;
        };

        bool has_control(const std::vector<ObservationControl>& controls,
                         ObservationIdentity identity) noexcept {
            for (const auto& control : controls) {
                if (control.identity == identity) {
                    return true;
                }
            }
            return false;
        }

        bool valid_snapshot(const ObservationSnapshot& snapshot) noexcept {
            for (std::size_t index = 0; index != snapshot.controls.size();
                 ++index) {
                const auto& control = snapshot.controls[index];
                if (control.identity == OBSERVATION_ROOT ||
                    control.type.empty() ||
                    (control.parent != OBSERVATION_ROOT &&
                     !has_control(snapshot.controls, control.parent))) {
                    return false;
                }
                for (std::size_t previous = 0; previous != index; ++previous) {
                    if (snapshot.controls[previous].identity ==
                        control.identity) {
                        return false;
                    }
                }
                for (const auto& property : control.properties) {
                    if (property.name.empty()) {
                        return false;
                    }
                }
            }
            return true;
        }

        std::uint32_t read_u32_value(const std::uint8_t* bytes) noexcept {
            return static_cast<std::uint32_t>(bytes[0]) |
                   static_cast<std::uint32_t>(bytes[1]) << 8 |
                   static_cast<std::uint32_t>(bytes[2]) << 16 |
                   static_cast<std::uint32_t>(bytes[3]) << 24;
        }

        std::uint64_t read_u64_value(const std::uint8_t* bytes) noexcept {
            std::uint64_t value = 0;
            for (unsigned index = 0; index != 8; ++index) {
                value |= static_cast<std::uint64_t>(bytes[index])
                         << (index * 8);
            }
            return value;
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

    ErrorCode observation_wire_decode_snapshot(
        const std::uint8_t* bytes, std::size_t size,
        ObservationSnapshot& result) noexcept {
        ObservationWireFrameHeader header;
        if (observation_wire_validate_frame(bytes, size, header) !=
                ErrorCode::SUCCESS ||
            header.kind != ObservationWireFrameKind::SNAPSHOT) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        Reader reader(bytes + OBSERVATION_WIRE_HEADER_SIZE,
                      header.payload_size);
        ObservationSnapshot next;
        next.window = header.window;
        next.revision = header.revision;
        std::uint32_t control_count = 0;
        if (!reader.read_u32(control_count)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        try {
            next.controls.reserve(control_count);
            for (std::uint32_t index = 0; index != control_count; ++index) {
                ObservationControl control;
                std::uint32_t property_count = 0;
                if (!reader.read_u64(control.identity) ||
                    !reader.read_u64(control.parent) ||
                    !reader.read_string(control.type) ||
                    !reader.read_u32(property_count)) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                control.properties.reserve(property_count);
                for (std::uint32_t property = 0; property != property_count;
                     ++property) {
                    ObservationProperty value;
                    if (!reader.read_string(value.name) ||
                        !reader.read_string(value.value)) {
                        return ErrorCode::INVALID_ARGUMENT;
                    }
                    control.properties.push_back(std::move(value));
                }
                next.controls.push_back(std::move(control));
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (!reader.empty() || !valid_snapshot(next)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        result = std::move(next);
        return ErrorCode::SUCCESS;
    }

    ErrorCode observation_wire_decode_change(
        const std::uint8_t* bytes, std::size_t size,
        ObservationChange& result) noexcept {
        ObservationWireFrameHeader header;
        if (observation_wire_validate_frame(bytes, size, header) !=
                ErrorCode::SUCCESS ||
            header.kind != ObservationWireFrameKind::CHANGE ||
            header.revision == 0) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        Reader reader(bytes + OBSERVATION_WIRE_HEADER_SIZE,
                      header.payload_size);
        ObservationChange next;
        std::uint8_t kind = 0;
        if (!reader.read_u8(kind) || kind > static_cast<std::uint8_t>(
                                           ObservationChangeKind::ACTION)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        next.revision = header.revision;
        next.kind = static_cast<ObservationChangeKind>(kind);
        if (!reader.read_u64(next.identity) ||
            next.identity == OBSERVATION_ROOT) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        try {
            switch (next.kind) {
                case ObservationChangeKind::ADD:
                    if (!reader.read_u64(next.parent) ||
                        !reader.read_string(next.type) || next.type.empty()) {
                        return ErrorCode::INVALID_ARGUMENT;
                    }
                    break;
                case ObservationChangeKind::REMOVE:
                    break;
                case ObservationChangeKind::PROPERTY:
                    if (!reader.read_string(next.property_name) ||
                        !reader.read_string(next.property_value) ||
                        next.property_name.empty()) {
                        return ErrorCode::INVALID_ARGUMENT;
                    }
                    break;
                case ObservationChangeKind::ACTION:
                    if (!reader.read_string(next.action) ||
                        next.action.empty()) {
                        return ErrorCode::INVALID_ARGUMENT;
                    }
                    break;
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (!reader.empty()) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        result = std::move(next);
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
