// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <thread>
#include <view_ferry/button.hpp>
#include <view_ferry/label.hpp>

#include "../read_only/link.hpp"
#include "interaction.hpp"

namespace interaction_demo {
    namespace {
        const char* click_source(ButtonClickSource source) noexcept {
            switch (source) {
                case ButtonClickSource::MOUSE:
                case ButtonClickSource::KEYBOARD:
                    return "Local";
                case ButtonClickSource::CONTROLLER:
                    return "Controller";
                case ButtonClickSource::AGENT:
                    return "Agent";
            }
            return "Unknown";
        }

        class ApprovalButton final : public Button {
        public:
            explicit ApprovalButton(Label& status) noexcept : status_(status) {}
            unsigned count() const noexcept { return count_.load(); }

        private:
            void on_click(const ButtonClickEvent& event) noexcept override {
                const auto count = ++count_;
                try {
                    const auto message =
                        approval_text(count, click_source(event.source));
                    (void)status_.set_text(message);
                    std::puts(message.c_str());
                    std::fflush(stdout);
                } catch (...) {
                    std::fputs("The approval display could not update.\n",
                               stderr);
                }
            }

            Label& status_;
            std::atomic<unsigned> count_{0};
        };

        class RunAgentButton final : public Button {
        public:
            bool take_request() noexcept { return requested_.exchange(false); }

        private:
            void on_click(const ButtonClickEvent&) noexcept override {
                requested_.store(true);
            }

            std::atomic<bool> requested_{false};
        };

        struct Host {
            Label heading;
            Label status;
            Label private_note;
            ApprovalButton approve{status};
            RunAgentButton run_agent;
            MainWindows window;
            ObservationSessionAccessPolicy shared_policy;
            ObservationIdentity approve_id = OBSERVATION_ROOT;

            bool construct(bool smoke) {
                if (window.construct() != OK ||
                    window.set_title("ViewFerry | Approval host") != OK ||
                    window.set_position(24, 80) != OK ||
                    window.set_size(WIDTH, HEIGHT) != OK ||
                    heading.set_text("Approval desk") != OK ||
                    heading.set_style(LabelStyle::TITLE) != OK ||
                    status.set_text(approval_text(0, "")) != OK ||
                    approve.set_text(APPROVE) != OK ||
                    !place(window, heading, 24, 16, 304, 40) ||
                    !place(window, status, 24, 62, 304, 32) ||
                    !place(window, approve, 24, 108, 152, 42)) {
                    return false;
                }
                ObservationSnapshot snapshot;
                if (window.observation_snapshot(snapshot) != OK) {
                    return false;
                }
                for (const auto& control : snapshot.controls) {
                    shared_policy.visible_controls.push_back(control.identity);
                    const auto* text = property(control, "text");
                    if (control.type == "button" && text && *text == APPROVE) {
                        approve_id = control.identity;
                    }
                }
                shared_policy.sharing_enabled = true;
                shared_policy.hidden_properties.push_back(PRIVATE_FIELD);

                // Attach host-only controls after selecting the shared tree.
                return approve_id != OBSERVATION_ROOT &&
                       run_agent.set_text("Run Agent") == OK &&
                       private_note.set_text(PRIVATE_NOTE) == OK &&
                       private_note.set_style(LabelStyle::MUTED) == OK &&
                       place(window, run_agent, 190, 108, 146, 42) &&
                       place(window, private_note, 24, 164, 312, 28) &&
                       (smoke || window.show() == OK);
            }
        };

        class Peer {
        public:
            Peer(Host& host, InteractionRole role) noexcept
                : host_(host), role_(role) {}
            ~Peer() noexcept {
                stopping_.store(true);
                if (worker_.joinable()) {
                    worker_.join();
                }
            }

            bool start(std::uint64_t client, bool smoke) {
                access_.client = client;
                access_.role = role_;
                access_.connection = ObservationSessionConnectionState::OPEN;
                access_.policy = host_.shared_policy;
                if (role_ != InteractionRole::VIEWER) {
                    access_.click_targets.push_back(host_.approve_id);
                }
                name_ = pipe_name(Process::current_id(), role_);
                if (link_.pipe.listen(name_) != OK ||
                    !process_.launch(role_, smoke)) {
                    return false;
                }
                drop_reply_ = smoke && role_ == InteractionRole::CONTROLLER;
                worker_ = std::thread([this, smoke] { serve(smoke); });
                return true;
            }

            bool exited() const noexcept { return process_.exited(); }
            bool succeeded(unsigned timeout_ms) const noexcept {
                return process_.exited(timeout_ms) && process_.succeeded();
            }
            std::uint32_t id() const noexcept { return process_.id(); }

        private:
            bool running() const noexcept {
                return !stopping_.load() && !process_.exited();
            }

            bool relisten() {
                const auto deadline =
                    Clock::now() + std::chrono::milliseconds(CONNECT_TIMEOUT);
                while (running()) {
                    if (link_.pipe.listen(name_) == OK) {
                        return true;
                    }
                    if (Clock::now() >= deadline) {
                        break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }
                return false;
            }

            void serve(bool smoke) {
                while (running()) {
                    if (link_.pipe.accept(IO_TIMEOUT) == OK &&
                        link_.pipe.peer_process_id() == process_.id()) {
                        if (role_ == InteractionRole::VIEWER && !smoke) {
                            publish_read_only(link_, host_.window,
                                              access_.policy, stopping_);
                        } else {
                            while (running() && exchange()) {
                            }
                        }
                    }
                    link_.pipe.close();
                    if (agent_final_state_sent_ || process_.exited(30) ||
                        !relisten()) {
                        break;
                    }
                }
                link_.pipe.close();
            }

            bool exchange() {
                Bytes bytes;
                InteractionRequest request;
                InteractionResult result;
                if (link_.pipe.receive(bytes, IO_TIMEOUT) != OK ||
                    interaction_decode_request(bytes.data(), bytes.size(),
                                               request) != OK ||
                    host_.window.interact(access_, request, result) != OK) {
                    return false;
                }
                if (drop_reply_ && request.kind == InteractionKind::INVOKE &&
                    result.status == InteractionStatus::APPLIED) {
                    // Commit the action and close before writing its reply.
                    // The same authenticated process must reconnect to check
                    // it.
                    drop_reply_ = false;
                    return false;
                }
                if (interaction_encode_result(result, bytes) != OK ||
                    link_.pipe.send(bytes, IO_TIMEOUT) != OK) {
                    return false;
                }
                if (role_ == InteractionRole::AGENT) {
                    // The agent exits after reading the state that follows
                    // its receipt. Only reconnect if that exchange is
                    // incomplete.
                    agent_final_state_sent_ =
                        agent_applied_ &&
                        request.kind == InteractionKind::QUERY;
                    agent_applied_ =
                        agent_applied_ ||
                        result.status == InteractionStatus::APPLIED;
                }
                return true;
            }

            Host& host_;
            const InteractionRole role_;
            Process process_;
            demo::Link link_;
            InteractionAccess access_;
            std::string name_;
            bool drop_reply_ = false;
            bool agent_applied_ = false;
            bool agent_final_state_sent_ = false;
            std::atomic<bool> stopping_{false};
            std::thread worker_;
        };

        bool smoke_test(Host& host) {
            Peer controller(host, InteractionRole::CONTROLLER);
            Peer agent(host, InteractionRole::AGENT);
            Peer observer(host, InteractionRole::VIEWER);
            constexpr unsigned CHILD_TIMEOUT = 8000;
            if (!controller.start(1, true) ||
                !controller.succeeded(CHILD_TIMEOUT) ||
                host.approve.count() != 1) {
                std::fputs("Controller recovery or replay failed.\n", stderr);
                return false;
            }
            if (!agent.start(2, true) || !agent.succeeded(CHILD_TIMEOUT) ||
                host.approve.count() != 2) {
                std::fputs("Agent discovery or activation failed.\n", stderr);
                return false;
            }
            if (!observer.start(3, true) ||
                !observer.succeeded(CHILD_TIMEOUT) ||
                host.approve.count() != 2) {
                std::fputs("Read-only observer verification failed.\n", stderr);
                return false;
            }
            std::printf(
                "host=%lu controller=%lu agent=%lu observer=%lu "
                "controller_reconnect=receipt replay=once stale=denied "
                "unknown=reported "
                "agent_lookup=role+name observer=read-only private=filtered "
                "approvals=2\n",
                static_cast<unsigned long>(Process::current_id()),
                static_cast<unsigned long>(controller.id()),
                static_cast<unsigned long>(agent.id()),
                static_cast<unsigned long>(observer.id()));
            return true;
        }

        bool run_host(Host& host) {
            Peer controller(host, InteractionRole::CONTROLLER);
            Peer observer(host, InteractionRole::VIEWER);
            if (!controller.start(1, false) || !observer.start(2, false)) {
                return false;
            }
            std::uint64_t next_client = 3;
            std::unique_ptr<Peer> agent;
            while (host.window.state() == MainWindowsState::READY) {
                if (agent && agent->exited()) {
                    const bool succeeded = agent->succeeded(0);
                    agent.reset();
                    (void)host.run_agent.set_text(succeeded ? "Run Agent again"
                                                            : "Retry Agent");
                    (void)host.run_agent.enable();
                }
                if (host.run_agent.take_request() && !agent) {
                    (void)host.run_agent.disable();
                    (void)host.run_agent.set_text("Agent running");
                    agent.reset(new Peer(host, InteractionRole::AGENT));
                    if (!agent->start(next_client++, false)) {
                        agent.reset();
                        (void)host.run_agent.set_text("Retry Agent");
                        (void)host.run_agent.enable();
                    }
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(40));
            }
            return true;
        }

        bool parse_host(const char* text, std::uint32_t& host) noexcept {
            errno = 0;
            char* end = nullptr;
            const auto value = std::strtoul(text, &end, 10);
            if (text == end || *end || errno || !value ||
                value > (std::numeric_limits<std::uint32_t>::max)()) {
                return false;
            }
            host = static_cast<std::uint32_t>(value);
            return host != Process::current_id();
        }
    }  // namespace
}  // namespace interaction_demo

int main(int argc, char** argv) {
    using namespace interaction_demo;
    try {
        if ((argc == 4 || argc == 5) && std::string(argv[1]) == "--child") {
            const bool smoke = argc == 5 && std::string(argv[4]) == "--smoke";
            std::uint32_t host = 0;
            if ((argc == 5 && !smoke) || !parse_host(argv[3], host)) {
                return 1;
            }
            for (const auto role :
                 {InteractionRole::VIEWER, InteractionRole::CONTROLLER,
                  InteractionRole::AGENT}) {
                if (std::string(argv[2]) == endpoint(role)) {
                    return run_client(role, host, smoke);
                }
            }
            return 1;
        }
        const bool smoke = argc == 2 && std::string(argv[1]) == "--smoke";
        if (argc != 1 && !smoke) {
            std::fputs("Usage: view_ferry_interaction_demo [--smoke]\n",
                       stderr);
            return 1;
        }
        Host host;
        if (!host.construct(smoke)) {
            std::fputs("Could not start the approval host.\n", stderr);
            return 2;
        }
        return (smoke ? smoke_test(host) : run_host(host)) ? 0 : 3;
    } catch (...) {
        return 4;
    }
}
