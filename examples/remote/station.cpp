// SPDX-License-Identifier: Apache-2.0

#include "station.hpp"

#include <openssl/rand.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <new>
#include <thread>
#include <utility>
#include <view_ferry/button.hpp>
#include <view_ferry/check_box.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/observation_interaction_wire.hpp>
#include <view_ferry/progress_bar.hpp>

#include "activity.hpp"
#include "sequence.hpp"
#include "stream.hpp"

namespace remote {
    namespace {
        using namespace view_ferry;
        constexpr auto OK = ErrorCode::SUCCESS;
        constexpr unsigned MAX_CONNECTIONS = 8;

        bool place(MainWindows& window, Control& control, int x, int y,
                   int width, int height) noexcept {
            return control.set_position({x, y}) == OK &&
                   control.set_size({width, height}) == OK &&
                   window.attach(control) == OK;
        }

        const char* source_name(ButtonClickSource source) noexcept {
            switch (source) {
                case ButtonClickSource::AGENT:
                    return "Agent";
                case ButtonClickSource::CONTROLLER:
                    return "Controller";
                default:
                    return "Local";
            }
        }

        struct Counter {
            Label summary;
            ProgressBar progress;
            Activity activity;
            std::atomic<unsigned> completed{0};
            ButtonClickSource last = ButtonClickSource::MOUSE;
            unsigned pending = 0;
            bool updating = false;

            void change(bool reset, ButtonClickSource source) noexcept {
                // Record every intent before calling setters that pump the UI
                // queue. A nested local click may supersede this display.
                completed = reset ? 0 : completed.load() + 1;
                last = source;
                ++pending;
                if (updating) {
                    return;
                }
                updating = true;
                do {
                    while (pending) {
                        --pending;
                        (void)activity.sample();
                    }
                    const auto count = completed.load();
                    try {
                        const auto message = std::to_string(count) +
                                             " completed    /    " +
                                             source_name(last);
                        if (summary.set_text(message) != OK ||
                            progress.set_value(count ? 1 + (count - 1) % 20
                                                     : 0) != OK) {
                            std::fputs("Could not update the task display.\n",
                                       stderr);
                        }
                    } catch (...) {
                        std::fputs("Could not format the task count.\n",
                                   stderr);
                    }
                } while (pending);
                updating = false;
            }
        };

        class TaskButton final : public Button {
        public:
            TaskButton(Counter& counter, bool reset) noexcept
                : counter_(counter), reset_(reset) {}

        private:
            void on_click(const ButtonClickEvent& event) noexcept override {
                counter_.change(reset_, event.source);
            }
            Counter& counter_;
            const bool reset_;
        };

        struct Permission final : CheckBox {
            Label description;
            std::atomic<bool> enabled{false};
            const std::string active_text = ALLOWED;
            const std::string paused_text = LOCKED;

            ErrorCode apply(bool value) noexcept {
                // The window thread reads this switch when it handles each
                // operation, including those already queued by a worker.
                enabled = value;
                const auto result =
                    description.set_text(value ? active_text : paused_text);
                if (result != OK) {
                    enabled = false;
                }
                return result;
            }

            void on_toggled(bool value) noexcept override {
                (void)apply(value);
            }
        };

        struct Peer {
            std::string fingerprint;
            InteractionAccess access;
            ActionNumbers numbers;
            std::atomic<bool> observing{false};
            Cursor cursor;
        };

        struct Worker {
            std::thread thread;
            std::atomic<bool> available{true};
        };
    }  // namespace

    Credentials credentials(const Endpoint& endpoint, const std::string& name) {
        const auto prefix = endpoint.directory + "/";
        return {prefix + "ca.pem", prefix + name + ".pem",
                prefix + name + ".key"};
    }

    struct Station::Impl {
        Counter counter;
        TaskButton advance{counter, false};
        TaskButton reset{counter, true};
        Label title, note, graph_title;
        Permission allow;
        MainWindows window;
        ObservationSessionAccessPolicy policy;
        ObservationIdentity advance_id = 0;
        ObservationIdentity reset_id = 0;
        ObservationIdentity local_window = 0;

        // A process-local ObservationHost ID can be reused after a restart.
        // VFIA requests instead address a fresh station incarnation.
        ObservationIdentity incarnation = 0;
        std::uint64_t next_session = 0;
        std::array<Peer, 3> peers;
        TlsListener listener;
        std::array<Worker, MAX_CONNECTIONS> workers;
        std::atomic<bool> stopping{false};
        std::thread acceptor;

        ~Impl() noexcept {
            stopping = true;
            if (acceptor.joinable()) {
                acceptor.join();
            }
            for (auto& worker : workers) {
                if (worker.thread.joinable()) {
                    worker.thread.join();
                }
            }
        }

        bool build(const Endpoint& endpoint, bool initial) {
            for (unsigned i = 0; i < SAMPLES; ++i) {
                if (counter.activity.sample() != OK) {
                    return false;
                }
            }
            if (window.construct() != OK ||
                window.set_title(HOST_TITLE) != OK ||
                (endpoint.x >= 0 &&
                 window.set_position(endpoint.x, endpoint.y) != OK) ||
                window.set_size(452, 370) != OK ||
                title.set_text("Task station") != OK ||
                title.set_style(LabelStyle::TITLE) != OK ||
                counter.summary.set_text("0 completed    /    Ready") != OK ||
                counter.progress.set_range(0, 20) != OK ||
                advance.set_text(ADVANCE) != OK ||
                reset.set_text(RESET) != OK ||
                allow.description.set_style(LabelStyle::MUTED) != OK ||
                allow.apply(initial) != OK ||
                graph_title.set_text(
                    "Simulated load    /    Last 32 samples") != OK ||
                graph_title.set_style(LabelStyle::MUTED) != OK ||
                !place(window, title, 24, 12, 184, 42) ||
                !place(window, counter.summary, 24, 59, 404, 30) ||
                !place(window, counter.progress, 24, 98, 404, 12) ||
                !place(window, advance, 24, 132, 196, 42) ||
                !place(window, reset, 232, 132, 196, 42) ||
                !place(window, allow.description, 219, 19, 220, 30) ||
                !place(window, graph_title, 24, 186, 404, 30) ||
                !place(window, counter.activity, 24, 222, 404, 82)) {
                return false;
            }

            ObservationSnapshot shared;
            if (window.observation_snapshot(shared) != OK) {
                return false;
            }
            local_window = shared.window;
            policy.sharing_enabled = true;
            policy.hidden_properties.push_back("error");
            for (const auto& node : shared.controls) {
                policy.visible_controls.push_back(node.identity);
                if (node.type == "button") {
                    for (const auto& property : node.properties) {
                        if (property.name == "text" &&
                            property.value == ADVANCE) {
                            advance_id = node.identity;
                        } else if (property.name == "text" &&
                                   property.value == RESET) {
                            reset_id = node.identity;
                        }
                    }
                }
            }
            // The sharing policy was frozen before these controls existed.
            return advance_id && reset_id &&
                   note.set_text(PRIVATE_NOTE) == OK &&
                   note.set_style(LabelStyle::MUTED) == OK &&
                   allow.set_checked(initial) == OK &&
                   allow.set_text("Allow remote actions") == OK &&
                   place(window, note, 277, 319, 151, 32) &&
                   place(window, allow, 24, 319, 244, 32);
        }

        bool identify(const Endpoint& endpoint) {
            const char* names[] = {"viewer", "controller", "agent"};
            const InteractionRole roles[] = {InteractionRole::VIEWER,
                                             InteractionRole::CONTROLLER,
                                             InteractionRole::AGENT};
            for (std::size_t i = 0; i < peers.size(); ++i) {
                auto& peer = peers[i];
                if (certificate_fingerprint(
                        credentials(endpoint, names[i]).certificate,
                        peer.fingerprint) != OK) {
                    return false;
                }
                for (std::size_t j = 0; j < i; ++j) {
                    if (peers[j].fingerprint == peer.fingerprint) {
                        return false;
                    }
                }
                auto& access = peer.access;
                access.client = i + 1;
                access.role = roles[i];
                access.connection = ObservationSessionConnectionState::OPEN;
                access.policy = policy;
                access.clicks_enabled = &allow.enabled;
                if (access.role != InteractionRole::VIEWER) {
                    access.click_targets.push_back(advance_id);
                }
                if (access.role == InteractionRole::CONTROLLER) {
                    access.click_targets.push_back(reset_id);
                }
            }
            return true;
        }

        bool respond(TlsChannel& channel, const Peer& peer,
                     InteractionRequest& request) {
            InteractionResult result;
            if (request.kind != InteractionKind::QUERY &&
                request.window != incarnation) {
                result.status = InteractionStatus::UNAVAILABLE;
                result.sequence = request.sequence;
            } else {
                if (request.kind != InteractionKind::QUERY) {
                    request.window = local_window;
                }
                if (window.interact(peer.access, request, result) != OK) {
                    return false;
                }
                if (result.status == InteractionStatus::SNAPSHOT) {
                    result.snapshot.window = incarnation;
                }
            }
            std::vector<std::uint8_t> reply;
            return interaction_encode_result(result, reply) == OK &&
                   channel.send(reply, TIMEOUT_MS) == OK;
        }

        bool wait_for_command(TlsChannel& channel) const noexcept {
            using Clock = std::chrono::steady_clock;
            const auto until = Clock::now() + std::chrono::seconds(30);
            while (!stopping && Clock::now() < until) {
                const auto status = channel.wait_readable(100);
                if (status != ErrorCode::TRANSPORT_TIMEOUT) {
                    return status == OK;
                }
            }
            return false;
        }

        bool command(TlsChannel& channel, Peer& peer,
                     std::vector<std::uint8_t>& input) {
            std::uint64_t reserved = 0;
            if (input == number_request()) {
                reserved = peer.numbers.reserve();
                if (!reserved ||
                    channel.send(number_reply(reserved), TIMEOUT_MS) != OK ||
                    channel.receive(input, TIMEOUT_MS) != OK || stopping) {
                    return false;
                }
            }
            InteractionRequest request;
            if (interaction_decode_request(input.data(), input.size(),
                                           request) != OK) {
                return false;
            }
            if (reserved && (request.kind != InteractionKind::INVOKE ||
                             request.sequence != reserved)) {
                return false;
            }
            if (!reserved && request.kind == InteractionKind::INVOKE) {
                // Peers that supply their own VFIA numbers also contribute
                // to this principal's high-water mark.
                peer.numbers.observe(request.sequence);
            }
            return respond(channel, peer, request);
        }

        void serve(TlsChannel& channel, std::uint64_t session) {
            std::string fingerprint;
            if (channel.authenticate(TIMEOUT_MS) != OK ||
                channel.peer_fingerprint(fingerprint) != OK) {
                return;
            }
            Peer* peer = nullptr;
            for (auto& user : peers) {
                if (fingerprint == user.fingerprint) {
                    peer = &user;
                    break;
                }
            }
            std::vector<std::uint8_t> input;
            if (!peer || channel.receive(input, TIMEOUT_MS) != OK || stopping) {
                return;
            }
            ObservationReadOnlyMessage hello;
            if (observation_read_only_decode(input, hello) == OK &&
                hello.kind == ObservationReadOnlyKind::HELLO) {
                if (!peer->observing.exchange(true)) {
                    (void)publish(channel, window, policy, hello, session,
                                  peer->cursor, stopping);
                    peer->observing = false;
                }
                return;
            }
            // Reuse the authenticated connection for any number of serial
            // VFIA requests. Resolve the live grant on every operation.
            while (!stopping && command(channel, *peer, input) &&
                   wait_for_command(channel)) {
                if (channel.receive(input, TIMEOUT_MS) != OK) {
                    return;
                }
            }
        }

        void process(Worker* worker, std::unique_ptr<TlsChannel> channel,
                     std::uint64_t session) noexcept {
            try {
                serve(*channel, session);
            } catch (...) {
                // A failed peer must not tear down other connections.
            }
            channel.reset();
            worker->available = true;
        }

        void accept() noexcept {
            while (!stopping && window.state() == MainWindowsState::READY) {
                std::unique_ptr<TlsChannel> channel(new (std::nothrow)
                                                        TlsChannel);
                if (!channel) {
                    break;
                }
                const auto status = listener.accept(*channel, 50);
                if (status == ErrorCode::TRANSPORT_TIMEOUT) {
                    continue;
                }
                if (status != OK) {
                    break;
                }
                for (auto& worker : workers) {
                    if (!worker.available) {
                        continue;
                    }
                    if (worker.thread.joinable()) {
                        worker.thread.join();
                    }
                    if (++next_session == 0) {
                        ++next_session;
                    }
                    worker.available = false;
                    try {
                        worker.thread =
                            std::thread(&Impl::process, this, &worker,
                                        std::move(channel), next_session);
                    } catch (...) {
                        worker.available = true;
                    }
                    break;
                }
            }
            stopping = true;
        }
    };

    Station::Station() noexcept = default;
    Station::~Station() noexcept = default;

    ErrorCode Station::start(const Endpoint& endpoint, bool allow_actions,
                             bool visible) noexcept {
        if (impl_) {
            return ErrorCode::ALREADY_CONSTRUCTED;
        }
        try {
            std::unique_ptr<Impl> next(new Impl);
            if (RAND_bytes(reinterpret_cast<unsigned char*>(&next->incarnation),
                           sizeof(next->incarnation)) != 1 ||
                !next->incarnation || !next->build(endpoint, allow_actions)) {
                return ErrorCode::WINDOW_CREATION_FAILED;
            }
            next->next_session = next->incarnation;
            if (!next->identify(endpoint)) {
                return ErrorCode::PEER_REJECTED;
            }
            const auto result =
                next->listener.listen(credentials(endpoint, "server"),
                                      endpoint.address, endpoint.port);
            if (result != OK) {
                return result;
            }
            if (visible && next->window.show() != OK) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            try {
                next->acceptor = std::thread(&Impl::accept, next.get());
            } catch (...) {
                return ErrorCode::THREAD_START_FAILED;
            }
            impl_ = std::move(next);
            return OK;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    bool Station::running() const noexcept {
        return impl_ && !impl_->stopping &&
               impl_->window.state() == MainWindowsState::READY;
    }

    std::uint16_t Station::port() const noexcept {
        return impl_ ? impl_->listener.port() : 0;
    }

    unsigned Station::completed() const noexcept {
        return impl_ ? impl_->counter.completed.load() : 0;
    }

    ErrorCode Station::set_actions(bool enabled) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        if (!enabled) {
            impl_->allow.enabled = false;
        }
        const auto status = impl_->allow.set_checked(enabled);
        return status == OK ? impl_->allow.apply(enabled) : status;
    }

    void Station::stop() noexcept { impl_.reset(); }
}  // namespace remote
