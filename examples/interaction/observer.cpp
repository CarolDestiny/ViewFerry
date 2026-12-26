// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <thread>
#include <view_ferry/observation_view.hpp>

#include "../read_only/link.hpp"
#include "interaction.hpp"

namespace interaction_demo {
    namespace {
        bool frame_count(const demo::Message& offer,
                         const ObservationSnapshot& state,
                         std::size_t& count) noexcept {
            if (offer.kind == demo::Kind::SNAPSHOT) {
                count = 1;
                return true;
            }
            if (offer.kind == demo::Kind::CHANGES &&
                offer.window == state.window &&
                offer.revision >= state.revision &&
                offer.revision - state.revision <=
                    OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES) {
                count =
                    static_cast<std::size_t>(offer.revision - state.revision);
                return true;
            }
            return false;
        }
    }  // namespace

    void publish_read_only(demo::Link& link, MainWindows& window,
                           const ObservationSessionAccessPolicy& policy,
                           const std::atomic<bool>& stopping) {
        demo::Message hello;
        ObservationSessionHello cursor;
        if (!link.receive(hello) ||
            observation_read_only_request(hello, {}, cursor) != OK) {
            return;
        }

        constexpr auto HEARTBEAT = std::chrono::milliseconds(900);
        constexpr std::uint64_t SESSION = 1;
        demo::Message confirmed;
        ObservationRevision through = 0;
        auto last_sent = Clock::now();
        while (!stopping.load()) {
            ObservationTransportPage page;
            auto error =
                window.observation_prepare_page(cursor, policy, page, through);
            if (error == ErrorCode::INVALID_ARGUMENT && cursor.last_window) {
                cursor.last_window = OBSERVATION_ROOT;
                cursor.last_revision = 0;
                error = window.observation_prepare_page(cursor, policy, page);
            }
            if (error != OK) {
                break;
            }
            if (page.batch.frames.empty() &&
                Clock::now() - last_sent < HEARTBEAT) {
                std::this_thread::sleep_for(std::chrono::milliseconds(80));
                continue;
            }
            demo::Message offer;
            if (observation_read_only_offer(SESSION, page.decision, offer) !=
                    OK ||
                !link.send(offer) ||
                page.decision.decision ==
                    ObservationSessionDecision::REJECTED) {
                return;
            }
            for (const auto& frame : page.batch.frames) {
                if (!link.send(frame)) {
                    return;
                }
            }
            demo::Message reply;
            if (!link.receive(reply) || !demo::same_cursor(offer, reply) ||
                reply.kind != demo::Kind::APPLIED) {
                return;
            }
            confirmed = std::move(reply);
            cursor.last_window = confirmed.window;
            cursor.last_revision = confirmed.revision;
            through = offer.kind == demo::Kind::CHANGES && page.has_more()
                          ? page.through
                          : 0;
            last_sent = Clock::now();
        }
        if (confirmed.session) {
            confirmed.kind = demo::Kind::FINISH;
            (void)link.send(confirmed);
        }
    }

    bool view_read_only(std::uint32_t host) {
        demo::Link link;
        ObservationView view;
        demo::Message hello;
        if (view.construct() != OK || view.set_size(WIDTH, HEIGHT) != OK ||
            view.set_position(24, 366) != OK ||
            ObservationView::capabilities(hello.supported_types) != OK ||
            link.pipe.connect(pipe_name(host, InteractionRole::VIEWER),
                              CONNECT_TIMEOUT) != OK ||
            link.pipe.peer_process_id() != host || !link.send(hello)) {
            return false;
        }

        bool shown = false;
        std::uint64_t session = 0;
        ObservationSnapshot state;
        state.window = OBSERVATION_ROOT;
        while (view.is_open()) {
            demo::Message offer;
            if (!link.receive(offer)) {
                break;
            }
            if (!session) {
                if (offer.kind != demo::Kind::SNAPSHOT) {
                    return false;
                }
                session = offer.session;
            }
            if (offer.session != session) {
                return false;
            }
            if (offer.kind == demo::Kind::FINISH) {
                return shown && offer.window == state.window &&
                       offer.revision == state.revision;
            }

            std::size_t count = 0;
            if (!frame_count(offer, state, count)) {
                return false;
            }
            ObservationTransportBatch batch;
            batch.window = offer.window;
            batch.decision = offer.kind == demo::Kind::SNAPSHOT
                                 ? ObservationSessionDecision::SNAPSHOT
                                 : ObservationSessionDecision::CHANGES;
            std::size_t remaining = OBSERVATION_TRANSPORT_MAX_BATCH_BYTES;
            for (std::size_t i = 0; i < count; ++i) {
                Bytes frame;
                if (!link.receive(frame) || frame.size() > remaining) {
                    return false;
                }
                remaining -= frame.size();
                batch.frames.push_back(std::move(frame));
            }
            if (observation_read_only_apply(offer, batch, state) != OK ||
                (!batch.frames.empty() && view.apply(state) != OK) ||
                (!shown && view.show() != OK)) {
                return false;
            }
            offer.kind = demo::Kind::APPLIED;
            offer.width = offer.height = 0;
            if (!link.send(offer)) {
                break;
            }
            shown = true;
        }
        return shown;
    }
}  // namespace interaction_demo
