// SPDX-License-Identifier: Apache-2.0

#include <mutex>
#include <thread>
#include <view_ferry/button.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/observation_view.hpp>

#include "interaction.hpp"

namespace interaction_demo {
    namespace {
        class Client {
        public:
            Client(InteractionRole role, std::uint32_t host)
                : host_(host), pipe_name_(pipe_name(host, role)) {}

            bool query(InteractionResult& result) {
                return exchange(InteractionRequest{}, result) &&
                       result.status == InteractionStatus::SNAPSHOT;
            }

            bool exchange(const InteractionRequest& request,
                          InteractionResult& result) {
                if (!pipe_.peer_process_id() &&
                    (pipe_.connect(pipe_name_, CONNECT_TIMEOUT) != OK ||
                     pipe_.peer_process_id() != host_)) {
                    pipe_.close();
                    return false;
                }
                Bytes bytes;
                if (interaction_encode_request(request, bytes) != OK ||
                    pipe_.send(bytes, IO_TIMEOUT) != OK ||
                    pipe_.receive(bytes, IO_TIMEOUT) != OK ||
                    interaction_decode_result(bytes.data(), bytes.size(),
                                              result) != OK ||
                    result.sequence != request.sequence) {
                    pipe_.close();
                    return false;
                }
                return true;
            }

            bool invoke_or_check_receipt(InteractionRequest request,
                                         InteractionResult& result) {
                if (exchange(request, result)) {
                    return true;
                }
                // A broken connection leaves delivery uncertain. Looking up
                // the same request cannot run the click again.
                request.kind = InteractionKind::RECEIPT;
                return exchange(request, result);
            }

        private:
            const std::uint32_t host_;
            const std::string pipe_name_;
            ObservationPipe pipe_;
        };

        InteractionRequest click(const InteractionResult& state,
                                 ObservationIdentity identity,
                                 std::uint64_t sequence) {
            InteractionRequest request;
            request.kind = InteractionKind::INVOKE;
            request.sequence = sequence;
            request.window = state.snapshot.window;
            request.expected_revision = state.snapshot.revision;
            request.identity = identity;
            request.action = "click";
            return request;
        }

        bool has_status(const InteractionResult& state, unsigned count,
                        const char* source) {
            const auto* text = approval_status(state.snapshot);
            return text && *text == approval_text(count, source);
        }

        bool is_filtered(const InteractionResult& state) noexcept {
            if (state.snapshot.controls.size() != 3) {
                return false;
            }
            for (const auto& control : state.snapshot.controls) {
                const auto* text = property(control, "text");
                if (property(control, PRIVATE_FIELD) ||
                    (text && *text == PRIVATE_NOTE)) {
                    return false;
                }
            }
            return true;
        }

        bool controller_smoke(Client& link) {
            InteractionResult initial;
            if (!link.query(initial) || !is_filtered(initial) ||
                !has_status(initial, 0, "")) {
                return false;
            }
            const auto target = initial.find_unique("button", APPROVE);
            if (!initial.can_click(target)) {
                return false;
            }
            auto request = click(initial, target, 1);
            InteractionResult lost;
            if (link.exchange(request, lost)) {
                return false;
            }
            request.kind = InteractionKind::RECEIPT;
            InteractionResult receipt;
            if (!link.exchange(request, receipt) ||
                receipt.status != InteractionStatus::APPLIED ||
                receipt.action_revision <= initial.snapshot.revision ||
                receipt.result_revision <= receipt.action_revision) {
                return false;
            }
            request.kind = InteractionKind::INVOKE;
            InteractionResult duplicate;
            if (!link.exchange(request, duplicate) ||
                duplicate.status != InteractionStatus::APPLIED ||
                duplicate.action_revision != receipt.action_revision ||
                duplicate.result_revision != receipt.result_revision) {
                return false;
            }
            request.sequence = 2;
            InteractionResult stale;
            if (!link.exchange(request, stale) ||
                stale.status != InteractionStatus::STALE) {
                return false;
            }
            request.kind = InteractionKind::RECEIPT;
            InteractionResult unknown;
            if (!link.exchange(request, unknown) ||
                unknown.status != InteractionStatus::UNKNOWN) {
                return false;
            }
            InteractionResult updated;
            return link.query(updated) && is_filtered(updated) &&
                   updated.snapshot.revision == receipt.result_revision &&
                   has_status(updated, 1, "Controller");
        }

        struct ShownAction {
            ObservationIdentity window = OBSERVATION_ROOT;
            ObservationRevision revision = 0;
            ObservationIdentity target = OBSERVATION_ROOT;
        };

        class ControllerButton final : public Button {
        public:
            void publish(const ShownAction& action) noexcept {
                const std::lock_guard<std::mutex> lock(mutex_);
                shown_ = action;
            }

            bool take_request(ShownAction& action) noexcept {
                const std::lock_guard<std::mutex> lock(mutex_);
                action = pending_;
                pending_ = ShownAction{};
                return action.target != OBSERVATION_ROOT;
            }

        private:
            void on_click(const ButtonClickEvent&) noexcept override {
                const std::lock_guard<std::mutex> lock(mutex_);
                if (pending_.target == OBSERVATION_ROOT) {
                    pending_ = shown_;
                }
            }

            std::mutex mutex_;
            ShownAction shown_;
            ShownAction pending_;
        };

        const char* action_feedback(InteractionStatus status) noexcept {
            switch (status) {
                case InteractionStatus::APPLIED:
                    return "Host confirmed the approval.";
                case InteractionStatus::STALE:
                    return "The host changed. Review the state and try again.";
                case InteractionStatus::UNAVAILABLE:
                case InteractionStatus::DENIED:
                    return "The host no longer offers this action.";
                default:
                    return "The request outcome is unconfirmed.";
            }
        }

        bool run_controller(Client& link) {
            Label heading;
            Label status;
            Label feedback;
            ControllerButton button;
            MainWindows window;
            if (window.construct() != OK ||
                window.set_title("ViewFerry | Controller") != OK ||
                window.set_position(420, 80) != OK ||
                window.set_size(WIDTH, HEIGHT) != OK ||
                heading.set_text("Approval controller") != OK ||
                heading.set_style(LabelStyle::TITLE) != OK ||
                status.set_text("Connecting to the host...") != OK ||
                feedback.set_style(LabelStyle::MUTED) != OK ||
                button.set_text(APPROVE) != OK || button.disable() != OK ||
                !place(window, heading, 24, 16, 304, 40) ||
                !place(window, status, 24, 62, 304, 32) ||
                !place(window, button, 24, 108, 152, 42) ||
                !place(window, feedback, 24, 162, 320, 42) ||
                window.show() != OK) {
                return false;
            }

            std::uint64_t sequence = 0;
            bool enabled = false;
            std::string shown;
            while (window.state() == MainWindowsState::READY) {
                ShownAction pressed;
                if (button.take_request(pressed)) {
                    (void)button.disable();
                    enabled = false;
                    InteractionRequest request;
                    request.kind = InteractionKind::INVOKE;
                    request.sequence = ++sequence;
                    request.window = pressed.window;
                    request.expected_revision = pressed.revision;
                    request.identity = pressed.target;
                    request.action = "click";
                    InteractionResult result;
                    const auto received =
                        link.invoke_or_check_receipt(request, result);
                    (void)feedback.set_text(action_feedback(
                        received ? result.status : InteractionStatus::UNKNOWN));
                }

                InteractionResult state;
                if (!link.query(state)) {
                    // Closing the host closes the private connection.
                    break;
                }
                const auto* text = approval_status(state.snapshot);
                if (text && *text != shown) {
                    if (enabled) {
                        (void)button.disable();
                        enabled = false;
                    }
                    shown = *text;
                    if (status.set_text(shown) != OK) {
                        break;
                    }
                }
                ShownAction next;
                next.window = state.snapshot.window;
                next.revision = state.snapshot.revision;
                const auto target = state.find_unique("button", APPROVE);
                const auto available = text && state.can_click(target);
                next.target = available ? target : OBSERVATION_ROOT;
                button.publish(next);
                if (available != enabled) {
                    (void)(available ? button.enable() : button.disable());
                    enabled = available;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(80));
            }
            return true;
        }

        bool run_agent(Client& link, bool smoke) {
            for (std::uint64_t sequence = 1; sequence <= 3; ++sequence) {
                InteractionResult state;
                if (!link.query(state) ||
                    (smoke && (!is_filtered(state) ||
                               !has_status(state, 1, "Controller")))) {
                    return false;
                }
                const auto target = state.find_unique("button", APPROVE);
                InteractionResult result;
                if (!state.can_click(target) ||
                    !link.invoke_or_check_receipt(
                        click(state, target, sequence), result)) {
                    return false;
                }
                if (result.status == InteractionStatus::STALE && !smoke) {
                    continue;
                }
                if (result.status != InteractionStatus::APPLIED) {
                    return false;
                }
                InteractionResult current;
                if (!link.query(current) ||
                    current.snapshot.revision < result.result_revision) {
                    return false;
                }
                const auto* before = approval_status(state.snapshot);
                const auto* after = approval_status(current.snapshot);
                return before && after && *before != *after &&
                       (current.snapshot.revision != result.result_revision ||
                        after->find("Last source: Agent") !=
                            std::string::npos) &&
                       (!smoke || (is_filtered(current) &&
                                   has_status(current, 2, "Agent")));
            }
            return false;
        }

        bool observer_smoke(Client& link, ObservationView& view) {
            InteractionResult state;
            if (!link.query(state) || !is_filtered(state) ||
                !has_status(state, 2, "Agent") ||
                !state.click_targets.empty()) {
                return false;
            }
            const auto target = state.find_unique("button", APPROVE);
            InteractionResult denied;
            if (target == OBSERVATION_ROOT || state.can_click(target) ||
                !link.exchange(click(state, target, 1), denied) ||
                denied.status != InteractionStatus::DENIED ||
                !link.query(state) || !has_status(state, 2, "Agent") ||
                view.apply(state.snapshot) != OK) {
                return false;
            }
            ObservationSnapshot rendered;
            if (view.rendered_snapshot(rendered) != OK) {
                return false;
            }
            const auto* text = approval_status(rendered);
            for (const auto& control : rendered.controls) {
                const auto* button = property(control, "text");
                const auto* enabled = property(control, "enabled");
                if (control.type == "button" && button && *button == APPROVE &&
                    enabled && *enabled == "false") {
                    return text && *text == approval_text(2, "Agent");
                }
            }
            return false;
        }

        bool run_observer(Client& link, std::uint32_t host, bool smoke) {
            if (!smoke) {
                return view_read_only(host);
            }
            ObservationView view;
            return view.construct() == OK && observer_smoke(link, view);
        }
    }  // namespace

    int run_client(InteractionRole role, std::uint32_t host, bool smoke) {
        Client link(role, host);
        switch (role) {
            case InteractionRole::CONTROLLER:
                return (smoke ? controller_smoke(link) : run_controller(link))
                           ? 0
                           : 5;
            case InteractionRole::AGENT:
                return run_agent(link, smoke) ? 0 : 6;
            case InteractionRole::VIEWER:
                return run_observer(link, host, smoke) ? 0 : 7;
        }
        return 1;
    }
}  // namespace interaction_demo
