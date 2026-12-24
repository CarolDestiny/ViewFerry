// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <utility>
#include <view_ferry/observation_read_only.hpp>

namespace view_ferry {
    namespace {
        using Kind = ObservationReadOnlyKind;
        using Message = ObservationReadOnlyMessage;
        using Bytes = std::vector<std::uint8_t>;
        constexpr auto OK = ErrorCode::SUCCESS;
        constexpr auto INVALID = ErrorCode::INVALID_ARGUMENT;
        constexpr auto GAP = ErrorCode::INVALID_STATE;
        constexpr std::size_t HEADER = 32;
        constexpr std::size_t MAX_TYPES = 64;
        constexpr std::size_t MAX_NAME = 63;

        void append(Bytes& out, std::uint64_t value, unsigned width) {
            for (unsigned i = 0; i < width; ++i) {
                out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
            }
        }

        std::uint64_t read(const Bytes& in, std::size_t at,
                           unsigned width) noexcept {
            std::uint64_t value = 0;
            for (unsigned i = 0; i < width; ++i) {
                value |= static_cast<std::uint64_t>(in[at + i]) << (8 * i);
            }
            return value;
        }

        bool valid(const Message& msg) noexcept {
            if ((msg.width == 0) != (msg.height == 0) ||
                (msg.width && msg.kind != Kind::SNAPSHOT)) {
                return false;
            }
            if (msg.kind != Kind::HELLO) {
                return msg.kind >= Kind::SNAPSHOT &&
                       msg.kind <= Kind::INVALID_REVISION &&
                       msg.version == OBSERVATION_SESSION_PROTOCOL_VERSION &&
                       msg.session && msg.window && !msg.requested_window &&
                       msg.supported_types.empty();
            }
            if ((msg.session == 0) != (msg.window == 0) ||
                (!msg.window && msg.revision) ||
                msg.supported_types.size() > MAX_TYPES) {
                return false;
            }
            const auto& types = msg.supported_types;
            for (auto it = types.begin(); it != types.end(); ++it) {
                if (it->empty() || it->size() > MAX_NAME ||
                    std::find(types.begin(), it, *it) != it) {
                    return false;
                }
                for (unsigned char c : *it) {
                    if (c < 33 || c > 126) {
                        return false;
                    }
                }
            }
            return true;
        }

        ErrorCode check_frame(const Bytes& frame, ObservationIdentity window,
                              ObservationRevision revision) noexcept {
            ObservationWireFrameHeader header;
            if (observation_wire_validate_frame(frame.data(), frame.size(),
                                                header) != OK ||
                frame.size() !=
                    OBSERVATION_WIRE_HEADER_SIZE + header.payload_size) {
                return INVALID;
            }
            return header.window == window && header.revision == revision ? OK
                                                                          : GAP;
        }
    }  // namespace

    ErrorCode observation_read_only_encode(const Message& message,
                                           Bytes& result) noexcept {
        if (!valid(message)) {
            return INVALID;
        }
        try {
            Bytes next{'V', 'F', 'R', 'O'};
            append(next, message.version, 2);
            next.push_back(static_cast<std::uint8_t>(message.kind));
            next.push_back(0);
            append(next, message.session, 8);
            append(next, message.window, 8);
            append(next, message.revision, 8);
            if (message.kind == Kind::SNAPSHOT) {
                append(next, message.width, 2);
                append(next, message.height, 2);
            } else if (message.kind == Kind::HELLO) {
                append(next, message.requested_window, 8);
                next.push_back(
                    static_cast<std::uint8_t>(message.supported_types.size()));
                for (const auto& type : message.supported_types) {
                    next.push_back(static_cast<std::uint8_t>(type.size()));
                    next.insert(next.end(), type.begin(), type.end());
                }
            }
            result.swap(next);
            return OK;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    ErrorCode observation_read_only_decode(const Bytes& bytes,
                                           Message& result) noexcept {
        if (bytes.size() < HEADER || bytes[0] != 'V' || bytes[1] != 'F' ||
            bytes[2] != 'R' || bytes[3] != 'O' || bytes[7]) {
            return INVALID;
        }
        Message next;
        next.version = static_cast<std::uint16_t>(read(bytes, 4, 2));
        next.kind = static_cast<Kind>(bytes[6]);
        next.session = read(bytes, 8, 8);
        next.window = read(bytes, 16, 8);
        next.revision = read(bytes, 24, 8);
        std::size_t pos = HEADER;
        if (next.kind == Kind::SNAPSHOT) {
            if (bytes.size() != HEADER + 4) {
                return INVALID;
            }
            next.width = static_cast<std::uint16_t>(read(bytes, pos, 2));
            next.height = static_cast<std::uint16_t>(read(bytes, pos + 2, 2));
            pos += 4;
        } else if (next.kind == Kind::HELLO) {
            if (bytes.size() < HEADER + 9) {
                return INVALID;
            }
            next.requested_window = read(bytes, pos, 8);
            pos += 8;
            const auto count = bytes[pos++];
            if (count > MAX_TYPES) {
                return INVALID;
            }
            try {
                for (unsigned i = 0; i < count; ++i) {
                    if (pos == bytes.size()) {
                        return INVALID;
                    }
                    const auto length = bytes[pos++];
                    if (length > MAX_NAME || length > bytes.size() - pos) {
                        return INVALID;
                    }
                    next.supported_types.emplace_back(
                        bytes.begin() + pos, bytes.begin() + pos + length);
                    pos += length;
                }
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
        if (pos != bytes.size() || !valid(next)) {
            return INVALID;
        }
        result = std::move(next);
        return OK;
    }

    ErrorCode observation_read_only_request(
        const Message& hello, const Message& confirmed,
        ObservationSessionHello& result) noexcept {
        if (hello.kind != Kind::HELLO || !valid(hello)) {
            return INVALID;
        }
        ObservationSessionHello next;
        next.protocol_version = hello.version;
        next.requested_window = hello.requested_window;
        if (confirmed.kind == Kind::APPLIED && valid(confirmed) &&
            hello.session == confirmed.session &&
            hello.window == confirmed.window &&
            hello.revision == confirmed.revision) {
            next.last_window = hello.window;
            next.last_revision = hello.revision;
        }
        result = next;
        return OK;
    }

    ErrorCode observation_read_only_offer(
        std::uint64_t session, const ObservationSessionDecisionResult& decision,
        Message& result) noexcept {
        Message next;
        next.session = session;
        next.window = decision.window;
        next.revision = decision.revision;
        if (decision.decision == ObservationSessionDecision::REJECTED) {
            switch (decision.rejection) {
                case ObservationSessionRejection::UNSUPPORTED_VERSION:
                    next.kind = Kind::UNSUPPORTED_VERSION;
                    break;
                case ObservationSessionRejection::WINDOW_UNAVAILABLE:
                    next.kind = Kind::WINDOW_UNAVAILABLE;
                    break;
                case ObservationSessionRejection::INVALID_REVISION:
                    next.kind = Kind::INVALID_REVISION;
                    break;
                default:
                    return INVALID;
            }
        } else if (decision.rejection == ObservationSessionRejection::NONE) {
            if (decision.decision == ObservationSessionDecision::SNAPSHOT) {
                next.kind = Kind::SNAPSHOT;
            } else if (decision.decision ==
                       ObservationSessionDecision::CHANGES) {
                next.kind = Kind::CHANGES;
            }
        }
        if (next.kind == Kind::HELLO || !valid(next)) {
            return INVALID;
        }
        result = std::move(next);
        return OK;
    }

    ErrorCode observation_read_only_apply(
        const Message& offer, const ObservationTransportBatch& batch,
        ObservationSnapshot& state) noexcept {
        ObservationTransportBatchValidationResult validation;
        if (!valid(offer) || offer.window != batch.window ||
            observation_transport_validate_batch(batch, validation) != OK) {
            return INVALID;
        }
        if (offer.kind == Kind::SNAPSHOT &&
            batch.decision == ObservationSessionDecision::SNAPSHOT) {
            const auto& frame = batch.frames.front();
            const auto checked =
                check_frame(frame, offer.window, offer.revision);
            return checked == OK ? observation_wire_decode_snapshot(
                                       frame.data(), frame.size(), state)
                                 : checked;
        }
        if (offer.kind != Kind::CHANGES ||
            batch.decision != ObservationSessionDecision::CHANGES) {
            return INVALID;
        }
        if (state.window != offer.window || offer.revision < state.revision ||
            offer.revision - state.revision != batch.frames.size()) {
            return GAP;
        }
        ObservationReplica staged;
        auto status = staged.apply_snapshot(state);
        if (status != OK) {
            return status;
        }
        auto revision = state.revision;
        for (const auto& frame : batch.frames) {
            status = check_frame(frame, offer.window, ++revision);
            if (status != OK) {
                return status;
            }
            ObservationChange change;
            status = observation_wire_decode_change(frame.data(), frame.size(),
                                                    change);
            if (status != OK) {
                return status;
            }
            status = staged.apply_change(change);
            if (status != OK) {
                return status;
            }
        }
        ObservationSnapshot next;
        status = staged.snapshot(next);
        if (status == OK) {
            state = std::move(next);
        }
        return status;
    }
}  // namespace view_ferry
