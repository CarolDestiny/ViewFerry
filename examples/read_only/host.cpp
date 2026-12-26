// SPDX-License-Identifier: Apache-2.0

#include "host.hpp"

#include <thread>

namespace demo {
    bool Host::construct(bool smoke) {
        const auto put = [this](Control& c, int x, int y, int w, int h) {
            return c.set_position({x, y}) == OK && c.set_size({w, h}) == OK &&
                   window.attach(c) == OK;
        };
        if (window.construct() != OK || window.set_size(520, 370) != OK ||
            window.set_position(40, 100) != OK ||
            window.set_title("ViewFerry | Host") != OK ||
            file.set_text("Field recordings  /  Coastline.wav") != OK ||
            status.set_text("Simulated transfer in progress") != OK ||
            progress.set_value(10) != OK ||
            pause.set_text("Pause transfer") != OK ||
            repeat.set_text("Repeat when complete") != OK ||
            repeat.set_checked(true) != OK ||
            rate.set_text("Custom rate indicator  /  2.5 MB/s") != OK ||
            local.set_text("Host only  /  Private workspace") != OK ||
            !put(file, 26, 22, 460, 32) || !put(status, 26, 66, 460, 28) ||
            !put(progress, 32, 110, 452, 18) || !put(pause, 30, 156, 176, 42) ||
            !put(repeat, 224, 156, 268, 42) || !put(rate, 26, 222, 460, 32)) {
            return false;
        }
        // Freeze a positive selection before attaching any private controls.
        ObservationSnapshot shared;
        if (window.observation_snapshot(shared) != OK ||
            shared.controls.empty()) {
            return false;
        }
        for (const auto& control : shared.controls) {
            policy.visible_controls.push_back(control.identity);
        }
        policy.hidden_properties = {"enabled"};
        policy.sharing_enabled = true;
        return put(local, 26, 292, 460, 32) && (smoke || window.show() == OK);
    }

    bool Session::open(bool smoke) {
        return host.construct(smoke) && link.pipe.listen(name) == OK &&
               viewer.launch(name, smoke) && reconnect();
    }

    bool Session::reconnect() {
        if (session) {
            link.pipe.close();
            // The previous client may still be processing the broken pipe.
            const auto deadline = Clock::now() + std::chrono::seconds(2);
            while (link.pipe.listen(name) != OK) {
                if (Clock::now() >= deadline || viewer.exited()) {
                    return false;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(4));
            }
        }
        Message hello;
        if (link.pipe.accept(TIMEOUT) != OK ||
            link.pipe.peer_process_id() != viewer.id() ||
            !link.receive(hello) ||
            observation_read_only_request(hello, confirmed, request) != OK) {
            return false;
        }
        if (!request.last_window) {
            pending_through = 0;
        }
        ++session;
        types = std::move(hello.supported_types);
        last_update = Clock::time_point{};
        return true;
    }

    bool Session::publish(bool smoke, bool drop_first) {
        const auto result = publish_page(smoke, drop_first);
        if (result != PublishResult::RESYNC) {
            return result == PublishResult::DONE;
        }
        // A gap can prompt one fresh snapshot. Do not retry another gap.
        return reconnect() && publish_page(smoke, false) == PublishResult::DONE;
    }

    Session::PublishResult Session::publish_page(bool smoke, bool drop_first) {
        ObservationTransportPage page;
        Message offer;
        unsigned int w = 0, h = 0;
        if (host.window.size(w, h) != OK || w > 65535 || h > 65535) {
            return PublishResult::FAILED;
        }
        auto cursor = request;
        auto through = pending_through;
        if (w && h && (w != width || h != height)) {
            cursor.last_window = OBSERVATION_ROOT;
            cursor.last_revision = 0;
            through = 0;
        }
        auto status = host.window.observation_prepare_page(cursor, host.policy,
                                                           page, through);
        if (status == ErrorCode::INVALID_ARGUMENT && cursor.last_window) {
            // A record that cannot be encoded may be absent from the latest
            // filtered snapshot. Try that snapshot once.
            cursor.last_window = OBSERVATION_ROOT;
            cursor.last_revision = 0;
            status =
                host.window.observation_prepare_page(cursor, host.policy, page);
        }
        if (status != OK ||
            observation_read_only_offer(session, page.decision, offer) != OK) {
            return PublishResult::FAILED;
        }
        if (offer.kind == Kind::SNAPSHOT && w && h) {
            offer.width = static_cast<std::uint16_t>(w);
            offer.height = static_cast<std::uint16_t>(h);
        }
        last_offer = offer.kind;
        frames = page.batch.frames.size();
        if (page.decision.decision == ObservationSessionDecision::REJECTED) {
            link.send(offer);
            return PublishResult::FAILED;
        }
        if (page.batch.frames.empty() && confirmed.session == session &&
            Clock::now() - last_update < std::chrono::seconds(2)) {
            return PublishResult::DONE;
        }
        if (drop_first && (frames != 2 || offer.kind != Kind::CHANGES)) {
            return PublishResult::FAILED;
        }
        if (smoke) {
            for (const auto& frame : page.batch.frames) {
                const std::string bytes(frame.begin(), frame.end());
                if (bytes.find("Private workspace") != std::string::npos ||
                    bytes.find("enabled") != std::string::npos) {
                    return PublishResult::FAILED;
                }
            }
        }

        frame_bytes = 0;
        const auto start = Clock::now();
        if (!link.send(offer)) {
            return PublishResult::FAILED;
        }
        for (std::size_t i = drop_first ? 1 : 0; i < frames; ++i) {
            if (!link.send(page.batch.frames[i])) {
                return PublishResult::FAILED;
            }
            frame_bytes += page.batch.frames[i].size();
        }
        Message reply;
        if (!link.receive(reply) || !same_cursor(offer, reply)) {
            return PublishResult::FAILED;
        }
        last_update = Clock::now();
        round_trip_us =
            std::chrono::duration<double, std::micro>(last_update - start)
                .count();
        if (reply.kind == Kind::RESYNC && offer.kind == Kind::CHANGES &&
            (drop_first || !smoke)) {
            confirmed = Message{};
            pending_through = 0;
            return PublishResult::RESYNC;
        }
        if (reply.kind != Kind::APPLIED || drop_first) {
            return PublishResult::FAILED;
        }
        if (offer.width) {
            width = offer.width;
            height = offer.height;
        }
        confirmed = std::move(reply);
        request.last_window = confirmed.window;
        request.last_revision = confirmed.revision;
        pending_through =
            offer.kind == Kind::CHANGES && page.has_more() ? page.through : 0;
        return PublishResult::DONE;
    }

    bool Session::finish() {
        Message finish = confirmed;
        finish.kind = Kind::FINISH;
        Message reply;
        return link.send(finish) && link.receive(reply) &&
               reply.kind == Kind::APPLIED && same_cursor(reply, finish) &&
               viewer.finished();
    }

    bool run(Session& session) {
        auto& host = session.host;
        bool paused = false;
        unsigned value = 10;
        while (host.window.state() == MainWindowsState::READY &&
               !session.viewer.exited()) {
            if (!session.pending_through) {
                const bool next = host.pause.paused.load();
                if (paused != next) {
                    paused = next;
                    if (!paused && value == 100) {
                        value = 0;
                    }
                    host.pause.set_text(
                        paused ? (value == 100 ? "Restart" : "Resume transfer")
                               : "Pause transfer");
                    host.status.set_text(
                        paused ? (value == 100 ? "Transfer complete"
                                               : "Transfer paused")
                               : "Simulated transfer in progress");
                }
                if (!paused) {
                    host.progress.set_value(value);
                    bool repeat = false;
                    if (value < 100) {
                        ++value;
                    } else if (host.repeat.is_checked(repeat) == OK && repeat) {
                        value = 0;
                    } else {
                        host.pause.paused.store(true);
                    }
                }
            }
            if (!session.publish()) {
                // The viewer releases its pipe just before its process exits.
                // Let a normal close finish before opening another listener.
                if (host.window.state() != MainWindowsState::READY ||
                    session.viewer.exited(150)) {
                    break;
                }
                if (session.link.pipe.peer_process_id() != 0 ||
                    !session.reconnect()) {
                    return session.viewer.exited() && session.viewer.finished();
                }
            }
            if (!session.pending_through) {
                std::this_thread::sleep_for(std::chrono::milliseconds(80));
            }
        }
        return session.viewer.exited() ? session.viewer.finished()
                                       : session.finish();
    }
}  // namespace demo

int main(int argc, char** argv) {
    try {
        const bool smoke = argc == 2 && std::string(argv[1]) == "--smoke";
        demo::Session session;
        if (!session.open(smoke)) {
            std::fprintf(stderr,
                         "Could not start the host and viewer or negotiate the "
                         "local pipe.\n");
            return 1;
        }
        return (smoke ? demo::smoke_test(session) : demo::run(session)) ? 0 : 2;
    } catch (...) {
        return 3;
    }
}
