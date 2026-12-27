// SPDX-License-Identifier: Apache-2.0

#include <chrono>
#include <utility>
#include <view_ferry/remote_view.hpp>

namespace view_ferry {
    namespace {
        using Bytes = std::vector<std::uint8_t>;
        using Clock = std::chrono::steady_clock;
        using Milliseconds = std::chrono::milliseconds;
        using Kind = ObservationReadOnlyKind;
        using Message = ObservationReadOnlyMessage;
        using Decision = ObservationSessionDecision;
        using FrameKind = ObservationWireFrameKind;
        constexpr auto OK = ErrorCode::SUCCESS;
        constexpr auto INVALID = ErrorCode::INVALID_ARGUMENT;
        constexpr auto PROTOCOL = ErrorCode::PROTOCOL_ERROR;
        constexpr auto TIMEOUT = ErrorCode::TRANSPORT_TIMEOUT;

        class Transfer {
        public:
            Transfer(RemoteChannel& channel, unsigned timeout_ms) noexcept
                : channel_(channel),
                  deadline_(Clock::now() + Milliseconds(timeout_ms)) {}

            ErrorCode send(const Bytes& bytes) noexcept {
                const auto timeout = remaining();
                return timeout ? finish(channel_.send(bytes, timeout))
                               : TIMEOUT;
            }

            ErrorCode receive(Bytes& bytes) noexcept {
                const auto timeout = remaining();
                if (!timeout) {
                    return TIMEOUT;
                }
                const auto status = finish(channel_.receive(bytes, timeout));
                if (status == OK &&
                    (bytes.empty() || bytes.size() > REMOTE_MAX_RECORD_BYTES)) {
                    return PROTOCOL;
                }
                return status;
            }

        private:
            unsigned remaining() const noexcept {
                const auto duration = deadline_ - Clock::now();
                if (duration <= Clock::duration::zero()) {
                    return 0;
                }
                auto whole = std::chrono::duration_cast<Milliseconds>(duration);
                if (whole < duration) {
                    ++whole;
                }
                return static_cast<unsigned>(whole.count());
            }

            ErrorCode finish(ErrorCode status) const noexcept {
                return status == OK && Clock::now() >= deadline_ ? TIMEOUT
                                                                 : status;
            }

            RemoteChannel& channel_;
            Clock::time_point deadline_;
        };

        ErrorCode send_message(Transfer& transfer,
                               const Message& message) noexcept {
            try {
                Bytes bytes(0);
                const auto status =
                    observation_read_only_encode(message, bytes);
                return status == OK ? transfer.send(bytes) : status;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        ErrorCode decode_message(Transfer& transfer,
                                 Message& message) noexcept {
            try {
                Bytes bytes(0);
                const auto received = transfer.receive(bytes);
                if (received != OK) {
                    return received;
                }
                const auto decoded =
                    observation_read_only_decode(bytes, message);
                return decoded == INVALID ? PROTOCOL : decoded;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        bool rejected(Kind kind) noexcept {
            return kind == Kind::UNSUPPORTED_VERSION ||
                   kind == Kind::WINDOW_UNAVAILABLE ||
                   kind == Kind::INVALID_REVISION;
        }

        bool same_cursor(const Message& offer, const Message& reply) noexcept {
            return offer.session == reply.session &&
                   offer.window == reply.window &&
                   offer.revision == reply.revision;
        }

        FrameKind expected_kind(Kind kind) noexcept {
            return kind == Kind::SNAPSHOT ? FrameKind::SNAPSHOT
                                          : FrameKind::CHANGE;
        }

        bool read_frame(const Bytes& bytes, const Message& offer,
                        ObservationWireFrameHeader& header) noexcept {
            return bytes.size() <= REMOTE_MAX_RECORD_BYTES &&
                   observation_wire_validate_frame(bytes.data(), bytes.size(),
                                                   header) == OK &&
                   bytes.size() ==
                       OBSERVATION_WIRE_HEADER_SIZE + header.payload_size &&
                   header.kind == expected_kind(offer.kind) &&
                   header.window == offer.window;
        }

        bool valid_page(const Message& offer,
                        const ObservationTransportBatch& batch) noexcept {
            const auto count = batch.frames.size();
            const bool snapshot = offer.kind == Kind::SNAPSHOT &&
                                  batch.decision == Decision::SNAPSHOT;
            const bool changes = offer.kind == Kind::CHANGES &&
                                 batch.decision == Decision::CHANGES;
            ObservationTransportBatchValidationResult validation;
            if ((!snapshot && !changes) || offer.window != batch.window ||
                observation_transport_validate_batch(batch, validation) != OK ||
                (changes && offer.revision < count)) {
                return false;
            }
            auto revision = snapshot || count == 0
                                ? offer.revision
                                : offer.revision - (count - 1);
            for (const auto& frame : batch.frames) {
                ObservationWireFrameHeader header;
                if (!read_frame(frame, offer, header) ||
                    header.revision != revision) {
                    return false;
                }
                // The offer may end at the last representable revision.
                if (revision < offer.revision) {
                    ++revision;
                }
            }
            return true;
        }

        ErrorCode request_snapshot(Transfer& transfer,
                                   const Message& offer) noexcept {
            try {
                auto reply = offer;
                reply.kind = Kind::RESYNC;
                const auto sent = send_message(transfer, reply);
                return sent == OK ? ErrorCode::INVALID_STATE : sent;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        ErrorCode receive_frames(Transfer& transfer, const Message& offer,
                                 std::size_t count,
                                 std::vector<Bytes>& frames) noexcept {
            try {
                // Use the size constructor so a debug iterator allocation
                // cannot escape from a noexcept default constructor.
                std::vector<Bytes> next(0);
                next.reserve(count);
                std::size_t remaining_bytes =
                    OBSERVATION_TRANSPORT_MAX_BATCH_BYTES;
                for (std::size_t i = 0; i < count; ++i) {
                    next.emplace_back(0);
                    auto& bytes = next.back();
                    const auto status = transfer.receive(bytes);
                    if (status != OK) {
                        return status;
                    }
                    ObservationWireFrameHeader header;
                    if (bytes.size() > remaining_bytes ||
                        !read_frame(bytes, offer, header) ||
                        header.revision > offer.revision) {
                        return PROTOCOL;
                    }
                    remaining_bytes -= bytes.size();
                    if (header.revision == offer.revision) {
                        // A missing frame can bring forward the final revision.
                        // Recover without waiting for the unsent record.
                        break;
                    }
                }
                frames.swap(next);
                return OK;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        ErrorCode receive_page(Transfer& transfer, std::uint64_t active_session,
                               ObservationSnapshot& state,
                               Message& offer) noexcept {
            try {
                Message next;
                const auto header = decode_message(transfer, next);
                if (header != OK) {
                    return header;
                }
                if (active_session && next.session != active_session) {
                    return PROTOCOL;
                }
                if (rejected(next.kind)) {
                    return ErrorCode::PEER_REJECTED;
                }
                if (next.kind == Kind::FINISH) {
                    if (!active_session || next.window != state.window ||
                        next.revision != state.revision) {
                        return PROTOCOL;
                    }
                    offer = std::move(next);
                    return OK;
                }
                if (active_session && (next.window != state.window ||
                                       next.revision < state.revision)) {
                    return PROTOCOL;
                }

                std::size_t count;
                if (next.kind == Kind::SNAPSHOT) {
                    count = 1;
                } else if (next.kind == Kind::CHANGES &&
                           next.window == state.window &&
                           next.revision >= state.revision &&
                           next.revision - state.revision <=
                               OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES) {
                    count = static_cast<std::size_t>(next.revision -
                                                     state.revision);
                } else {
                    return PROTOCOL;
                }
                if (!count) {
                    // A zero-change page carries the existing cursor only.
                    offer = std::move(next);
                    return OK;
                }

                ObservationTransportBatch batch;
                batch.window = next.window;
                batch.decision = next.kind == Kind::SNAPSHOT
                                     ? Decision::SNAPSHOT
                                     : Decision::CHANGES;
                const auto received =
                    receive_frames(transfer, next, count, batch.frames);
                if (received != OK) {
                    return received;
                }
                const auto applied =
                    observation_read_only_apply(next, batch, state);
                if (applied == ErrorCode::INVALID_STATE &&
                    next.kind == Kind::CHANGES) {
                    return request_snapshot(transfer, next);
                }
                if (applied != OK) {
                    return applied == INVALID ||
                                   applied == ErrorCode::INVALID_STATE
                               ? PROTOCOL
                               : applied;
                }
                offer = std::move(next);
                return OK;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
    }  // namespace

    ErrorCode remote_send_message(RemoteChannel& channel,
                                  const Message& message,
                                  unsigned timeout_ms) noexcept {
        Transfer transfer(channel, timeout_ms);
        return send_message(transfer, message);
    }

    ErrorCode remote_receive_message(RemoteChannel& channel, Message& message,
                                     unsigned timeout_ms) noexcept {
        Transfer transfer(channel, timeout_ms);
        return decode_message(transfer, message);
    }

    ErrorCode remote_publish_page(RemoteChannel& channel, const Message& offer,
                                  const ObservationTransportBatch& batch,
                                  Message& reply,
                                  unsigned timeout_ms) noexcept {
        try {
            Transfer transfer(channel, timeout_ms);
            if (!valid_page(offer, batch)) {
                return INVALID;
            }
            Message next;
            auto status = send_message(transfer, offer);
            if (status != OK) {
                return status;
            }
            for (const auto& frame : batch.frames) {
                status = transfer.send(frame);
                if (status != OK) {
                    return status;
                }
            }
            status = decode_message(transfer, next);
            if (status != OK) {
                return status;
            }
            if (!same_cursor(offer, next)) {
                return PROTOCOL;
            }
            if (next.kind != Kind::APPLIED && next.kind != Kind::RESYNC) {
                return rejected(next.kind) ? ErrorCode::PEER_REJECTED
                                           : PROTOCOL;
            }
            reply = std::move(next);
            return OK;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    ErrorCode remote_receive_page(RemoteChannel& channel,
                                  std::uint64_t active_session,
                                  ObservationSnapshot& state, Message& offer,
                                  unsigned timeout_ms) noexcept {
        Transfer transfer(channel, timeout_ms);
        return receive_page(transfer, active_session, state, offer);
    }
}  // namespace view_ferry
