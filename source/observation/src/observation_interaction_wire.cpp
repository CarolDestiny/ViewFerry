// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <unordered_set>
#include <utility>
#include <view_ferry/observation_interaction_wire.hpp>
#include <view_ferry/observation_wire.hpp>

#include "observation_utf8.hpp"

namespace view_ferry {
    namespace {
        using Bytes = std::vector<std::uint8_t>;
        constexpr std::uint8_t MAGIC[] = {'V', 'F', 'I', 'A'};
        constexpr std::uint8_t REQUEST = 1;
        constexpr std::uint8_t RESPONSE = 2;
        constexpr std::size_t HEADER_SIZE = 8;
        constexpr std::size_t REQUEST_SIZE = HEADER_SIZE + 4 * 8 + 2 * 2;
        constexpr std::size_t RESPONSE_SIZE = HEADER_SIZE + 3 * 8;
        constexpr std::size_t SNAPSHOT_RESPONSE_SIZE = RESPONSE_SIZE + 2 * 4;
        constexpr std::size_t MAX_FRAME_SIZE =
            OBSERVATION_WIRE_MAX_PAYLOAD + OBSERVATION_WIRE_HEADER_SIZE;

        std::uint64_t read_le(const std::uint8_t* bytes,
                              unsigned width) noexcept {
            std::uint64_t value = 0;
            for (unsigned index = 0; index != width; ++index) {
                value |= static_cast<std::uint64_t>(bytes[index])
                         << (8 * index);
            }
            return value;
        }

        void append_le(Bytes& bytes, std::uint64_t value, unsigned width) {
            for (unsigned index = 0; index != width; ++index) {
                bytes.push_back(static_cast<std::uint8_t>(value));
                value >>= 8;
            }
        }

        bool ascii_letter(unsigned char byte) noexcept {
            return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
        }

        bool valid_action(const char* bytes, std::size_t size) noexcept {
            if (size == 0 || size > INTERACTION_WIRE_MAX_ACTION ||
                (!ascii_letter(bytes[0]) && bytes[0] != '_')) {
                return false;
            }
            for (std::size_t index = 1; index < size; ++index) {
                const unsigned char byte = bytes[index];
                if (!ascii_letter(byte) && byte != '_' &&
                    (byte < '0' || byte > '9')) {
                    return false;
                }
            }
            return true;
        }

        bool valid_argument(const char* bytes, std::size_t size) noexcept {
            return size <= INTERACTION_WIRE_MAX_ARGUMENT &&
                   observation_detail::valid_utf8(bytes, size);
        }

        bool is_action_request(InteractionKind kind) noexcept {
            return kind == InteractionKind::INVOKE ||
                   kind == InteractionKind::RECEIPT;
        }

        bool valid_result_fields(const InteractionResult& response) noexcept {
            if (static_cast<std::uint8_t>(response.status) >
                static_cast<std::uint8_t>(InteractionStatus::PENDING)) {
                return false;
            }
            if (response.status == InteractionStatus::SNAPSHOT) {
                return response.sequence == 0 &&
                       response.action_revision == 0 &&
                       response.result_revision == 0;
            }
            if (!response.click_targets.empty() ||
                !response.snapshot.controls.empty() ||
                response.snapshot.revision != 0 ||
                response.snapshot.window != ObservationSnapshot{}.window) {
                return false;
            }
            if (response.status == InteractionStatus::APPLIED) {
                return response.sequence != 0 &&
                       response.action_revision != 0 &&
                       response.action_revision <= response.result_revision;
            }
            return response.action_revision == 0 &&
                   response.result_revision == 0;
        }

        bool valid_click_targets(const InteractionResult& response) {
            if (response.click_targets.empty()) {
                return true;
            }
            if (response.click_targets.size() >
                response.snapshot.controls.size()) {
                return false;
            }
            std::unordered_set<ObservationIdentity> remaining(
                response.click_targets.begin(), response.click_targets.end());
            if (remaining.size() != response.click_targets.size()) {
                return false;
            }
            for (const auto& control : response.snapshot.controls) {
                if (control.type == "button") {
                    remaining.erase(control.identity);
                }
            }
            return remaining.empty();
        }

        Bytes frame_header(std::uint8_t direction, std::uint8_t code) {
            return {MAGIC[0],
                    MAGIC[1],
                    MAGIC[2],
                    MAGIC[3],
                    static_cast<std::uint8_t>(INTERACTION_WIRE_VERSION),
                    static_cast<std::uint8_t>(INTERACTION_WIRE_VERSION >> 8),
                    direction,
                    code};
        }

        bool valid_header(const std::uint8_t* bytes, std::size_t size,
                          std::uint8_t direction) noexcept {
            return bytes && size >= HEADER_SIZE && size <= MAX_FRAME_SIZE &&
                   std::equal(MAGIC, MAGIC + sizeof(MAGIC), bytes) &&
                   read_le(bytes + 4, 2) == INTERACTION_WIRE_VERSION &&
                   bytes[6] == direction;
        }
    }  // namespace

    ErrorCode interaction_encode_request(const InteractionRequest& request,
                                         Bytes& result) noexcept {
        const bool query = request.kind == InteractionKind::QUERY;
        if (query) {
            if (request.sequence != 0 || request.window != OBSERVATION_ROOT ||
                request.expected_revision != 0 ||
                request.identity != OBSERVATION_ROOT ||
                !request.action.empty() || !request.argument.empty()) {
                return ErrorCode::INVALID_ARGUMENT;
            }
        } else if (!is_action_request(request.kind) || request.sequence == 0 ||
                   request.window == OBSERVATION_ROOT ||
                   request.identity == OBSERVATION_ROOT ||
                   !valid_action(request.action.data(),
                                 request.action.size()) ||
                   !valid_argument(request.argument.data(),
                                   request.argument.size())) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        try {
            auto next =
                frame_header(REQUEST, static_cast<std::uint8_t>(request.kind));
            if (!query) {
                next.reserve(REQUEST_SIZE + request.action.size() +
                             request.argument.size());
                append_le(next, request.sequence, 8);
                append_le(next, request.window, 8);
                append_le(next, request.expected_revision, 8);
                append_le(next, request.identity, 8);
                append_le(next, request.action.size(), 2);
                append_le(next, request.argument.size(), 2);
                next.insert(next.end(), request.action.begin(),
                            request.action.end());
                next.insert(next.end(), request.argument.begin(),
                            request.argument.end());
            }
            result.swap(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode interaction_decode_request(const std::uint8_t* bytes,
                                         std::size_t size,
                                         InteractionRequest& result) noexcept {
        if (!valid_header(bytes, size, REQUEST)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        InteractionRequest next;
        next.kind = static_cast<InteractionKind>(bytes[7]);
        if (next.kind == InteractionKind::QUERY) {
            if (size != HEADER_SIZE) {
                return ErrorCode::INVALID_ARGUMENT;
            }
        } else {
            if (!is_action_request(next.kind) || size < REQUEST_SIZE) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            next.sequence = read_le(bytes + 8, 8);
            next.window = read_le(bytes + 16, 8);
            next.expected_revision = read_le(bytes + 24, 8);
            next.identity = read_le(bytes + 32, 8);
            const auto action_size = read_le(bytes + 40, 2);
            const auto argument_size = read_le(bytes + 42, 2);
            if (next.sequence == 0 || next.window == OBSERVATION_ROOT ||
                next.identity == OBSERVATION_ROOT ||
                action_size + argument_size != size - REQUEST_SIZE) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            const auto* action =
                reinterpret_cast<const char*>(bytes + REQUEST_SIZE);
            const auto* argument = action + action_size;
            if (!valid_action(action, action_size) ||
                !valid_argument(argument, argument_size)) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            try {
                next.action.assign(action, action_size);
                next.argument.assign(argument, argument_size);
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
        result = std::move(next);
        return ErrorCode::SUCCESS;
    }

    ErrorCode interaction_encode_result(const InteractionResult& response,
                                        Bytes& result) noexcept {
        if (!valid_result_fields(response)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        try {
            Bytes snapshot;
            std::size_t size = RESPONSE_SIZE;
            if (response.status == InteractionStatus::SNAPSHOT) {
                const auto click_count = response.click_targets.size();
                if (click_count >
                        (MAX_FRAME_SIZE - SNAPSHOT_RESPONSE_SIZE) / 8 ||
                    !valid_click_targets(response)) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                const auto code = observation_wire_encode_snapshot(
                    response.snapshot, snapshot);
                if (code != ErrorCode::SUCCESS) {
                    return code;
                }
                size = SNAPSHOT_RESPONSE_SIZE + click_count * 8;
                if (snapshot.size() > MAX_FRAME_SIZE - size) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                size += snapshot.size();
            }
            auto next = frame_header(
                RESPONSE, static_cast<std::uint8_t>(response.status));
            next.reserve(size);
            append_le(next, response.sequence, 8);
            append_le(next, response.action_revision, 8);
            append_le(next, response.result_revision, 8);
            if (response.status == InteractionStatus::SNAPSHOT) {
                append_le(next, snapshot.size(), 4);
                append_le(next, response.click_targets.size(), 4);
                next.insert(next.end(), snapshot.begin(), snapshot.end());
                for (const auto identity : response.click_targets) {
                    append_le(next, identity, 8);
                }
            }
            result.swap(next);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode interaction_decode_result(const std::uint8_t* bytes,
                                        std::size_t size,
                                        InteractionResult& result) noexcept {
        if (!valid_header(bytes, size, RESPONSE) || size < RESPONSE_SIZE) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        InteractionResult next;
        next.status = static_cast<InteractionStatus>(bytes[7]);
        next.sequence = read_le(bytes + 8, 8);
        next.action_revision = read_le(bytes + 16, 8);
        next.result_revision = read_le(bytes + 24, 8);
        if (!valid_result_fields(next)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (next.status == InteractionStatus::SNAPSHOT) {
            if (size < SNAPSHOT_RESPONSE_SIZE) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            const auto snapshot_size = read_le(bytes + 32, 4);
            const auto click_count = read_le(bytes + 36, 4);
            const auto payload_size = size - SNAPSHOT_RESPONSE_SIZE;
            if (snapshot_size > payload_size ||
                payload_size - snapshot_size != click_count * 8) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            const auto* snapshot_bytes = bytes + SNAPSHOT_RESPONSE_SIZE;
            const auto code = observation_wire_decode_snapshot(
                snapshot_bytes, snapshot_size, next.snapshot);
            if (code != ErrorCode::SUCCESS) {
                return code;
            }
            if (click_count > next.snapshot.controls.size()) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            try {
                next.click_targets.reserve(click_count);
                const auto* click_bytes = snapshot_bytes + snapshot_size;
                for (std::uint64_t index = 0; index != click_count; ++index) {
                    next.click_targets.push_back(read_le(click_bytes, 8));
                    click_bytes += 8;
                }
                if (!valid_click_targets(next)) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        } else if (size != RESPONSE_SIZE) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        result = std::move(next);
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
