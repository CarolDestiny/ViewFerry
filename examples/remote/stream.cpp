// SPDX-License-Identifier: Apache-2.0

#include "stream.hpp"

#include <chrono>
#include <limits>
#include <thread>
#include <utility>
#include <view_ferry/observation_view.hpp>

namespace remote {
    namespace {
        using namespace view_ferry;
        using Clock = std::chrono::steady_clock;
        using Milliseconds = std::chrono::milliseconds;
        using Message = ObservationReadOnlyMessage;
        using Kind = ObservationReadOnlyKind;
        constexpr auto OK = ErrorCode::SUCCESS;
        constexpr unsigned TIMEOUT_MS = 4000;
        constexpr unsigned POLL_MS = 33;
        constexpr unsigned HEARTBEAT_MS = 2000;

        ErrorCode prepare(MainWindows& window,
                          const ObservationSessionAccessPolicy& policy,
                          const ObservationSessionHello& request,
                          std::uint64_t session, const Cursor& cursor,
                          ObservationTransportPage& page,
                          Message& offer) noexcept {
            unsigned width = 0, height = 0;
            auto status = window.size(width, height);
            if (status != OK) {
                return status;
            }
            constexpr auto MAX_SIZE =
                (std::numeric_limits<std::uint16_t>::max)();
            if (width > MAX_SIZE || height > MAX_SIZE) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            auto from = request;
            auto through = from.last_window ? cursor.through : 0;
            if (width && height &&
                (width != cursor.width || height != cursor.height)) {
                from.last_window = OBSERVATION_ROOT;
                from.last_revision = 0;
                through = 0;
            }
            status =
                window.observation_prepare_page(from, policy, page, through);
            if (status == ErrorCode::INVALID_ARGUMENT && from.last_window) {
                // A new snapshot can exclude a hidden or unencodable change.
                from.last_window = OBSERVATION_ROOT;
                from.last_revision = 0;
                status = window.observation_prepare_page(from, policy, page);
            }
            if (status != OK) {
                return status;
            }
            status = observation_read_only_offer(session, page.decision, offer);
            if (status == OK && offer.kind == Kind::SNAPSHOT && width &&
                height) {
                offer.width = static_cast<std::uint16_t>(width);
                offer.height = static_cast<std::uint16_t>(height);
            }
            return status;
        }

        bool matches(const Message& first, const Message& second) noexcept {
            return first.session == second.session &&
                   first.window == second.window &&
                   first.revision == second.revision;
        }

        unsigned remaining(Clock::time_point deadline) noexcept {
            const auto interval = deadline - Clock::now();
            if (interval <= Clock::duration::zero()) {
                return 0;
            }
            auto whole = std::chrono::duration_cast<Milliseconds>(interval);
            if (whole < interval) {
                ++whole;
            }
            return static_cast<unsigned>(whole.count());
        }

        ErrorCode finish(RemoteChannel& channel, const Message& confirmed) {
            Message offer;
            offer.kind = Kind::FINISH;
            offer.session = confirmed.session;
            offer.window = confirmed.window;
            offer.revision = confirmed.revision;
            const auto deadline = Clock::now() + Milliseconds(TIMEOUT_MS);
            const auto sent =
                remote_send_message(channel, offer, remaining(deadline));
            if (sent != OK) {
                return sent;
            }
            Message reply;
            const auto received =
                remote_receive_message(channel, reply, remaining(deadline));
            if (received != OK) {
                return received;
            }
            return reply.kind == Kind::APPLIED && matches(offer, reply)
                       ? OK
                       : ErrorCode::PROTOCOL_ERROR;
        }

        ErrorCode publish_pages(RemoteChannel& channel, MainWindows& window,
                                const ObservationSessionAccessPolicy& policy,
                                const Message& hello, std::uint64_t session,
                                Cursor& cursor,
                                const std::atomic<bool>& stopping) {
            if (!session || session == hello.session ||
                session == cursor.confirmed.session) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            ObservationSessionHello request;
            auto status =
                observation_read_only_request(hello, cursor.confirmed, request);
            if (status != OK) {
                return status;
            }
            auto next_heartbeat = Clock::now();
            while (!stopping.load()) {
                ObservationTransportPage page;
                Message offer;
                status = prepare(window, policy, request, session, cursor, page,
                                 offer);
                if (status != OK) {
                    // A title-bar close may beat the listener's stop flag.
                    // A confirmed subscriber still needs a terminal record.
                    if (cursor.confirmed.session == session &&
                        window.state() != MainWindowsState::READY) {
                        break;
                    }
                    return status;
                }
                if (page.decision.decision ==
                    ObservationSessionDecision::REJECTED) {
                    status = remote_send_message(channel, offer, TIMEOUT_MS);
                    return status == OK ? ErrorCode::PEER_REJECTED : status;
                }
                if (!page.batch.frames.empty() ||
                    Clock::now() >= next_heartbeat) {
                    Message reply;
                    status = remote_publish_page(channel, offer, page.batch,
                                                 reply, TIMEOUT_MS);
                    if (status != OK) {
                        return status;
                    }
                    if (reply.kind == Kind::RESYNC) {
                        cursor = Cursor{};
                        return ErrorCode::INVALID_STATE;
                    }
                    if (offer.kind == Kind::SNAPSHOT) {
                        cursor.width = offer.width;
                        cursor.height = offer.height;
                    }
                    cursor.confirmed = std::move(reply);
                    cursor.through = page.has_more() ? page.through : 0;
                    request.last_window = cursor.confirmed.window;
                    request.last_revision = cursor.confirmed.revision;
                    next_heartbeat = Clock::now() + Milliseconds(HEARTBEAT_MS);
                }
                if (!cursor.through && !stopping.load()) {
                    std::this_thread::sleep_for(Milliseconds(POLL_MS));
                }
            }
            // FINISH acknowledges the last page on this connection. If the
            // worker stopped before it offered one, just let the channel close.
            return cursor.confirmed.session == session
                       ? finish(channel, cursor.confirmed)
                       : OK;
        }
    }  // namespace

    ErrorCode publish(RemoteChannel& channel, MainWindows& window,
                      const ObservationSessionAccessPolicy& policy,
                      const Message& hello, std::uint64_t session,
                      Cursor& cursor,
                      const std::atomic<bool>& stopping) noexcept {
        try {
            return publish_pages(channel, window, policy, hello, session,
                                 cursor, stopping);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    Replica::Replica() { state_.window = OBSERVATION_ROOT; }

    ErrorCode Replica::begin(RemoteChannel& channel,
                             const ObservationView* view) noexcept {
        try {
            channel_ = nullptr;
            session_ = 0;
            awaiting_ack_ = false;
            finishing_ = false;
            Message hello;
            auto status =
                view ? view->available_types(hello.supported_types)
                     : ObservationView::capabilities(hello.supported_types);
            if (status != OK) {
                return status;
            }
            if (confirmed_session_) {
                hello.session = confirmed_session_;
                hello.window = state_.window;
                hello.revision = state_.revision;
            }
            status = remote_send_message(channel, hello, TIMEOUT_MS);
            if (status == OK) {
                channel_ = &channel;
            }
            return status;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    ErrorCode Replica::receive(RemoteChannel& channel,
                               Message& offer) noexcept {
        if (channel_ != &channel || awaiting_ack_) {
            return ErrorCode::INVALID_STATE;
        }
        try {
            Message next;
            ErrorCode status;
            if (session_) {
                status = remote_receive_page(channel, session_, state_, next,
                                             TIMEOUT_MS);
            } else {
                ObservationSnapshot first;
                first.window = OBSERVATION_ROOT;
                if (confirmed_session_) {
                    first = state_;
                }
                status =
                    remote_receive_page(channel, 0, first, next, TIMEOUT_MS);
                if (status == OK) {
                    if (next.session == confirmed_session_) {
                        status = ErrorCode::PROTOCOL_ERROR;
                    } else {
                        state_ = std::move(first);
                    }
                }
            }
            if (status != OK) {
                channel_ = nullptr;
                if (status == ErrorCode::INVALID_STATE) {
                    confirmed_session_ = 0;
                }
                return status;
            }
            session_ = next.session;
            confirmed_session_ = 0;
            awaiting_ack_ = true;
            finishing_ = next.kind == Kind::FINISH;
            offer = std::move(next);
            return OK;
        } catch (...) {
            channel_ = nullptr;
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    ErrorCode Replica::acknowledge(RemoteChannel& channel) noexcept {
        if (channel_ != &channel || !awaiting_ack_) {
            return ErrorCode::INVALID_STATE;
        }
        try {
            Message reply;
            reply.kind = Kind::APPLIED;
            reply.session = session_;
            reply.window = state_.window;
            reply.revision = state_.revision;
            const auto status = remote_send_message(channel, reply, TIMEOUT_MS);
            awaiting_ack_ = false;
            if (status == OK) {
                confirmed_session_ = session_;
            }
            if (status != OK || finishing_) {
                channel_ = nullptr;
            }
            return status;
        } catch (...) {
            awaiting_ack_ = false;
            channel_ = nullptr;
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    const ObservationSnapshot& Replica::snapshot() const noexcept {
        return state_;
    }

    void Replica::reset() noexcept {
        channel_ = nullptr;
        session_ = 0;
        confirmed_session_ = 0;
        awaiting_ack_ = false;
        finishing_ = false;
        state_.window = OBSERVATION_ROOT;
        state_.revision = 0;
        state_.controls.clear();
    }
}  // namespace remote
