// SPDX-License-Identifier: Apache-2.0

#ifdef _WIN32
#include <windows.h>
#endif

#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>
#include <view_ferry/button.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/observation_interaction.hpp>
#include <view_ferry/observation_transport.hpp>
#ifdef _WIN32
#include <view_ferry/panel.hpp>
#endif

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return false;                                                 \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;

    class ActionButton final : public Button {
    public:
        explicit ActionButton(Label& status) : status_(status) {}

        void duplicate_in_callback(MainWindows& window,
                                   const InteractionAccess& access,
                                   const InteractionRequest& request) noexcept {
            window_ = &window;
            access_ = &access;
            request_ = &request;
            repeat_.store(true);
        }

#ifdef _WIN32
        std::atomic<HWND> native{nullptr};
        std::atomic<DWORD> callback_thread{0};
#else
        std::thread::id focus_thread;
        std::atomic<std::thread::id> callback_thread{std::thread::id()};
#endif
        std::atomic<unsigned> count{0};
        std::atomic<ButtonClickSource> source{ButtonClickSource::MOUSE};
        std::atomic<InteractionStatus> nested{InteractionStatus::UNKNOWN};
        std::atomic<ErrorCode> nested_error{ErrorCode::INVALID_STATE};
        std::atomic<ErrorCode> label_error{ErrorCode::INVALID_STATE};

    protected:
        void on_focus_gained() noexcept override {
#ifdef _WIN32
            native.store(GetFocus());
#else
            focus_thread = std::this_thread::get_id();
#endif
        }

        void on_click(const ButtonClickEvent& event) noexcept override {
#ifdef _WIN32
            callback_thread.store(GetCurrentThreadId());
#else
            callback_thread.store(std::this_thread::get_id());
#endif
            source.store(event.source);
            if (repeat_.exchange(false)) {
                InteractionResult result;
                nested_error.store(
                    window_->interact(*access_, *request_, result));
                nested.store(result.status);
            }
            switch (event.source) {
                case ButtonClickSource::MOUSE:
                case ButtonClickSource::KEYBOARD:
                    label_error.store(status_.set_text(local_text_));
                    break;
                case ButtonClickSource::CONTROLLER:
                    label_error.store(status_.set_text(controller_text_));
                    break;
                case ButtonClickSource::AGENT:
                    label_error.store(status_.set_text(agent_text_));
                    break;
            }
            ++count;
        }

    private:
        Label& status_;
        const std::string local_text_ = "Local callback";
        const std::string controller_text_ = "Controller callback";
        const std::string agent_text_ = "Agent callback";
        std::atomic<bool> repeat_{false};
        MainWindows* window_ = nullptr;
        const InteractionAccess* access_ = nullptr;
        const InteractionRequest* request_ = nullptr;
    };

    const std::string* property(const ObservationControl& control,
                                const char* name) noexcept {
        for (const auto& item : control.properties) {
            if (item.name == name) {
                return &item.value;
            }
        }
        return nullptr;
    }

    ObservationIdentity named_control(const ObservationSnapshot& snapshot,
                                      const char* type,
                                      const char* name) noexcept {
        for (const auto& control : snapshot.controls) {
            const auto* text = property(control, "text");
            if (control.type == type && text && *text == name) {
                return control.identity;
            }
        }
        return OBSERVATION_ROOT;
    }

    struct Fixture {
        Label status;
        Label secret;
        Button private_button;
#ifdef _WIN32
        Panel container;
#else
        struct Group final : Control {
        } container;
#endif
        ActionButton launch{status};
        InteractionAccess controller;
        InteractionAccess agent;
        MainWindows window;
        ObservationIdentity target = OBSERVATION_ROOT;
        ObservationIdentity status_id = OBSERVATION_ROOT;
        ObservationIdentity private_id = OBSERVATION_ROOT;

        bool start() {
            VF_CHECK(window.construct() == ErrorCode::SUCCESS);
            VF_CHECK(window.set_size(240, 160) == ErrorCode::SUCCESS);
            VF_CHECK(container.set_size({210, 110}) == ErrorCode::SUCCESS);
            VF_CHECK(launch.set_size({134, 30}) == ErrorCode::SUCCESS);
            VF_CHECK(launch.set_text("Launch") == ErrorCode::SUCCESS);
            VF_CHECK(status.set_text("Waiting") == ErrorCode::SUCCESS);
            VF_CHECK(secret.set_text("Hidden field") == ErrorCode::SUCCESS);
            VF_CHECK(private_button.set_text("Private operation") ==
                     ErrorCode::SUCCESS);
            VF_CHECK(window.attach(container) == ErrorCode::SUCCESS);
            VF_CHECK(window.attach(launch, container) == ErrorCode::SUCCESS);
            VF_CHECK(window.attach(status) == ErrorCode::SUCCESS);
            VF_CHECK(window.attach(secret) == ErrorCode::SUCCESS);
            VF_CHECK(window.attach(private_button) == ErrorCode::SUCCESS);

            ObservationSnapshot snapshot;
            VF_CHECK(window.observation_snapshot(snapshot) ==
                     ErrorCode::SUCCESS);
            target = named_control(snapshot, "button", "Launch");
            status_id = named_control(snapshot, "label", "Waiting");
            private_id = named_control(snapshot, "button", "Private operation");
            VF_CHECK(target != OBSERVATION_ROOT &&
                     status_id != OBSERVATION_ROOT &&
                     private_id != OBSERVATION_ROOT);

            controller = access(1, InteractionRole::CONTROLLER);
            agent = access(2, InteractionRole::AGENT);
            return true;
        }

        InteractionAccess access(std::uint64_t client,
                                 InteractionRole role) const {
            InteractionAccess access;
            access.client = client;
            access.role = role;
            access.connection = ObservationSessionConnectionState::OPEN;
            access.policy.sharing_enabled = true;
            access.policy.visible_controls = {target, status_id};
            access.policy.hidden_properties = {"enabled"};
            access.click_targets = {target};
            return access;
        }
    };

    InteractionRequest click(const ObservationSnapshot& snapshot,
                             ObservationIdentity target,
                             std::uint64_t sequence) {
        InteractionRequest request;
        request.kind = InteractionKind::INVOKE;
        request.sequence = sequence;
        request.window = snapshot.window;
        request.expected_revision = snapshot.revision;
        request.identity = target;
        request.action = "click";
        return request;
    }

    bool acquire(Fixture& probe, const InteractionAccess& access,
                 InteractionResult& result) {
        VF_CHECK(probe.window.interact(access, InteractionRequest(), result) ==
                     ErrorCode::SUCCESS &&
                 result.status == InteractionStatus::SNAPSHOT);
        return true;
    }

    bool click_appears_in_log(const Fixture& probe, ObservationRevision after,
                              const char* value,
                              const InteractionResult* result) {
        std::vector<ObservationChange> changes;
        VF_CHECK(probe.window.observation_changes(after, changes) ==
                 ErrorCode::SUCCESS);
        VF_CHECK(changes.size() == 2);
        const auto& action = changes[0];
        const auto& effect = changes[1];
        VF_CHECK(action.kind == ObservationChangeKind::ACTION &&
                 action.action == "click" && action.identity == probe.target);
        VF_CHECK(effect.kind == ObservationChangeKind::PROPERTY &&
                 effect.identity == probe.status_id &&
                 effect.property_name == "text" &&
                 effect.property_value == value);
        VF_CHECK(action.revision == after + 1 &&
                 effect.revision == action.revision + 1);
        if (result) {
            VF_CHECK(result->action_revision == action.revision &&
                     result->result_revision == effect.revision);
        }
        return true;
    }

    bool live_permission() {
        std::atomic<bool> enabled{false};
        Fixture probe;
        VF_CHECK(probe.start());
        probe.controller.clicks_enabled = &enabled;
        // A grant already copied by the transport still observes revocation.
        const auto grant = probe.controller;
        InteractionResult state, reply;
        VF_CHECK(acquire(probe, grant, state) && state.click_targets.empty());
        enabled = true;
        VF_CHECK(acquire(probe, grant, state) && state.can_click(probe.target));
        auto request = click(state.snapshot, probe.target, 1);
        enabled = false;
        VF_CHECK(probe.window.interact(grant, request, reply) ==
                     ErrorCode::SUCCESS &&
                 reply.status == InteractionStatus::DENIED &&
                 probe.launch.count == 0);
        enabled = true;
        VF_CHECK(probe.window.interact(grant, request, reply) ==
                     ErrorCode::SUCCESS &&
                 reply.status == InteractionStatus::APPLIED &&
                 probe.launch.count == 1);
        enabled = false;
        request.kind = InteractionKind::RECEIPT;
        VF_CHECK(probe.window.interact(grant, request, reply) ==
                     ErrorCode::SUCCESS &&
                 reply.status == InteractionStatus::DENIED &&
                 probe.launch.count == 1);
        VF_CHECK(acquire(probe, grant, state) && state.click_targets.empty() &&
                 !state.snapshot.controls.empty());
        return probe.window.destruct() == ErrorCode::SUCCESS;
    }

    bool sources_and_receipts() {
        Fixture probe;
        VF_CHECK(probe.start());
        VF_CHECK(probe.window.show() == ErrorCode::SUCCESS);
        VF_CHECK(probe.launch.focus() == ErrorCode::SUCCESS);
        InteractionResult query;
#ifdef _WIN32
        const HWND child = probe.launch.native.load();
        DWORD owner_process = 0;
        const auto owner_thread =
            GetWindowThreadProcessId(child, &owner_process);
        VF_CHECK(owner_process == GetCurrentProcessId() &&
                 owner_thread != GetCurrentThreadId());

        // Send native keyboard messages to this process's focused child.
        VF_CHECK(acquire(probe, probe.controller, query));
        const auto local_after = query.snapshot.revision;
        SendMessageW(child, WM_KEYDOWN, VK_SPACE, 0);
        SendMessageW(child, WM_KEYUP, VK_SPACE, 0);
        VF_CHECK(probe.launch.count.load() == 1 &&
                 probe.launch.source.load() == ButtonClickSource::KEYBOARD &&
                 probe.launch.callback_thread.load() == owner_thread &&
                 probe.launch.label_error.load() == ErrorCode::SUCCESS);
        VF_CHECK(click_appears_in_log(probe, local_after, "Local callback",
                                      nullptr));
#else
        // Native XCB keyboard input is exercised by main_windows.x11_native.
        const auto owner_thread = probe.launch.focus_thread;
        VF_CHECK(owner_thread != std::thread::id() &&
                 owner_thread != std::this_thread::get_id());
#endif
        const auto local_count = probe.launch.count.load();

        VF_CHECK(acquire(probe, probe.controller, query));
        const auto remote = click(query.snapshot, probe.target, 1);
        probe.launch.duplicate_in_callback(probe.window, probe.controller,
                                           remote);
        InteractionResult applied;
        VF_CHECK(probe.window.interact(probe.controller, remote, applied) ==
                     ErrorCode::SUCCESS &&
                 applied.status == InteractionStatus::APPLIED &&
                 applied.sequence == remote.sequence);
        VF_CHECK(probe.launch.count.load() == local_count + 1 &&
                 probe.launch.source.load() == ButtonClickSource::CONTROLLER &&
                 probe.launch.callback_thread.load() == owner_thread &&
                 probe.launch.label_error.load() == ErrorCode::SUCCESS &&
                 probe.launch.nested_error.load() == ErrorCode::SUCCESS &&
                 probe.launch.nested.load() == InteractionStatus::PENDING);
        VF_CHECK(click_appears_in_log(probe, remote.expected_revision,
                                      "Controller callback", &applied));

        // A passive observer receives the callback's visible effect in order.
        ObservationSessionHello hello;
        hello.last_window = remote.window;
        hello.last_revision = remote.expected_revision;
        ObservationTransportBatch batch;
        ObservationSessionDecisionResult decision;
        VF_CHECK(probe.window.observation_prepare(
                     hello, probe.controller.policy, batch, decision) ==
                     ErrorCode::SUCCESS &&
                 decision.decision == ObservationSessionDecision::CHANGES &&
                 decision.revision == applied.result_revision &&
                 batch.frames.size() == 2);
        ObservationChange change;
        const auto& action_frame = batch.frames.front();
        VF_CHECK(observation_wire_decode_change(action_frame.data(),
                                                action_frame.size(),
                                                change) == ErrorCode::SUCCESS &&
                 change.kind == ObservationChangeKind::ACTION &&
                 change.revision == applied.action_revision &&
                 change.identity == probe.target && change.action == "click");
        const auto& effect_frame = batch.frames.back();
        VF_CHECK(observation_wire_decode_change(effect_frame.data(),
                                                effect_frame.size(),
                                                change) == ErrorCode::SUCCESS &&
                 change.kind == ObservationChangeKind::PROPERTY &&
                 change.revision == applied.result_revision &&
                 change.identity == probe.status_id &&
                 change.property_name == "text" &&
                 change.property_value == "Controller callback");

        InteractionResult reply;
        auto receipt = remote;
        receipt.kind = InteractionKind::RECEIPT;
        auto reconnect = probe.controller;
        reconnect.connection = ObservationSessionConnectionState::CLOSED;
        VF_CHECK(probe.window.interact(reconnect, receipt, reply) ==
                     ErrorCode::SUCCESS &&
                 reply.status == InteractionStatus::DENIED);
        reconnect.connection = ObservationSessionConnectionState::OPEN;
        VF_CHECK(probe.window.interact(reconnect, receipt, reply) ==
                     ErrorCode::SUCCESS &&
                 reply.status == InteractionStatus::APPLIED &&
                 reply.sequence == remote.sequence &&
                 reply.action_revision == applied.action_revision &&
                 reply.result_revision == applied.result_revision);
        VF_CHECK(probe.window.interact(reconnect, remote, reply) ==
                     ErrorCode::SUCCESS &&
                 reply.status == InteractionStatus::APPLIED &&
                 reply.action_revision == applied.action_revision &&
                 reply.result_revision == applied.result_revision);
        auto revoked = reconnect;
        revoked.click_targets.clear();
        VF_CHECK(probe.window.interact(revoked, receipt, reply) ==
                     ErrorCode::SUCCESS &&
                 reply.status == InteractionStatus::DENIED &&
                 reply.action_revision == 0 && reply.result_revision == 0);
        VF_CHECK(probe.window.interact(probe.agent, receipt, reply) ==
                     ErrorCode::SUCCESS &&
                 reply.status == InteractionStatus::UNKNOWN);
        auto changed_receipt = receipt;
        ++changed_receipt.expected_revision;
        VF_CHECK(probe.window.interact(reconnect, changed_receipt, reply) ==
                     ErrorCode::SUCCESS &&
                 reply.status == InteractionStatus::CONFLICT &&
                 reply.action_revision == 0 && reply.result_revision == 0 &&
                 probe.launch.count.load() == local_count + 1);

        // Agents select a control using its role and filtered semantic name.
        VF_CHECK(acquire(probe, probe.agent, query));
        VF_CHECK(query.click_targets.size() == 1 &&
                 query.can_click(probe.target));
        const auto target = query.find_unique("button", "Launch");
        VF_CHECK(target == probe.target);
        const auto agent = click(query.snapshot, target, 1);
        VF_CHECK(probe.window.interact(probe.agent, agent, applied) ==
                     ErrorCode::SUCCESS &&
                 applied.status == InteractionStatus::APPLIED &&
                 applied.sequence == agent.sequence);
        VF_CHECK(probe.launch.count.load() == local_count + 2 &&
                 probe.launch.source.load() == ButtonClickSource::AGENT &&
                 probe.launch.callback_thread.load() == owner_thread &&
                 probe.launch.label_error.load() == ErrorCode::SUCCESS);
        VF_CHECK(click_appears_in_log(probe, agent.expected_revision,
                                      "Agent callback", &applied));
        VF_CHECK(probe.window.destruct() == ErrorCode::SUCCESS);
        return true;
    }

    bool no_effect(Fixture& probe, const InteractionAccess& access,
                   const InteractionRequest& action, InteractionStatus status,
                   InteractionStatus alternative = InteractionStatus::UNKNOWN) {
        const auto before_count = probe.launch.count.load();
        ObservationSnapshot before;
        VF_CHECK(probe.window.observation_snapshot(before) ==
                 ErrorCode::SUCCESS);
        InteractionResult reply;
        VF_CHECK(probe.window.interact(access, action, reply) ==
                 ErrorCode::SUCCESS);
        VF_CHECK(reply.status == status ||
                 (alternative != InteractionStatus::UNKNOWN &&
                  reply.status == alternative));
        VF_CHECK(reply.action_revision == 0 && reply.result_revision == 0 &&
                 reply.snapshot.controls.empty() &&
                 reply.click_targets.empty());
        ObservationSnapshot after;
        VF_CHECK(probe.window.observation_snapshot(after) ==
                     ErrorCode::SUCCESS &&
                 before.revision == after.revision &&
                 before_count == probe.launch.count.load());
        return true;
    }

    bool policy_and_lifecycle() {
        Fixture probe;
        VF_CHECK(probe.start());

        InteractionResult query;
        VF_CHECK(acquire(probe, probe.agent, query));
        VF_CHECK(query.snapshot.controls.size() == 3 &&
                 named_control(query.snapshot, "label", "Hidden field") ==
                     OBSERVATION_ROOT &&
                 named_control(query.snapshot, "button", "Private operation") ==
                     OBSERVATION_ROOT);
        for (const auto& control : query.snapshot.controls) {
            VF_CHECK(property(control, "enabled") == nullptr);
        }
        auto restricted = probe.agent;
        restricted.policy.hidden_properties.push_back("text");
        VF_CHECK(acquire(probe, restricted, query));
        for (const auto& control : query.snapshot.controls) {
            VF_CHECK(property(control, "text") == nullptr);
        }

        const auto action = click(query.snapshot, probe.target, 1);
        auto viewer = probe.access(3, InteractionRole::VIEWER);
        VF_CHECK(acquire(probe, viewer, query) && query.click_targets.empty());
        VF_CHECK(no_effect(probe, viewer, action, InteractionStatus::DENIED));
        restricted = probe.agent;
        restricted.policy.forbidden_actions = {"click"};
        VF_CHECK(acquire(probe, restricted, query) &&
                 query.click_targets.empty());
        VF_CHECK(
            no_effect(probe, restricted, action, InteractionStatus::DENIED));
        restricted = probe.agent;
        restricted.click_targets.clear();
        VF_CHECK(acquire(probe, restricted, query) &&
                 query.click_targets.empty());
        VF_CHECK(
            no_effect(probe, restricted, action, InteractionStatus::DENIED));
        restricted = probe.agent;
        restricted.policy.sharing_enabled = false;
        VF_CHECK(
            no_effect(probe, restricted, action, InteractionStatus::DENIED));

        // Selection and permission both apply even when a peer guesses an ID.
        restricted = probe.agent;
        restricted.click_targets.push_back(probe.private_id);
        auto private_action = action;
        private_action.identity = probe.private_id;
        VF_CHECK(no_effect(probe, restricted, private_action,
                           InteractionStatus::DENIED,
                           InteractionStatus::UNAVAILABLE));

        auto invalid = action;
        invalid.window++;
        VF_CHECK(no_effect(probe, probe.agent, invalid,
                           InteractionStatus::UNAVAILABLE));
        invalid = action;
        invalid.kind = InteractionKind::QUERY;
        VF_CHECK(no_effect(probe, probe.agent, invalid,
                           InteractionStatus::INVALID_REQUEST));
        invalid = action;
        invalid.sequence = 0;
        VF_CHECK(no_effect(probe, probe.agent, invalid,
                           InteractionStatus::INVALID_REQUEST));
        invalid = action;
        invalid.action = "focus";
        restricted = probe.agent;
        restricted.policy.allow_focus = true;
        VF_CHECK(
            no_effect(probe, restricted, invalid, InteractionStatus::DENIED));
        restricted = probe.agent;
        restricted.client = 0;
        VF_CHECK(
            no_effect(probe, restricted, action, InteractionStatus::DENIED));
        invalid = action;
        invalid.argument = "Unexpected argument";
        VF_CHECK(no_effect(probe, probe.agent, invalid,
                           InteractionStatus::INVALID_REQUEST));

        VF_CHECK(probe.container.disable() == ErrorCode::SUCCESS);
        VF_CHECK(acquire(probe, probe.agent, query) &&
                 query.click_targets.empty());
        VF_CHECK(no_effect(
            probe, probe.agent, click(query.snapshot, probe.target, 2),
            InteractionStatus::UNAVAILABLE, InteractionStatus::DENIED));
        VF_CHECK(probe.container.enable() == ErrorCode::SUCCESS);
        VF_CHECK(probe.container.hide() == ErrorCode::SUCCESS);
        VF_CHECK(acquire(probe, probe.agent, query) &&
                 query.click_targets.empty());
        VF_CHECK(no_effect(
            probe, probe.agent, click(query.snapshot, probe.target, 3),
            InteractionStatus::UNAVAILABLE, InteractionStatus::DENIED));
        VF_CHECK(probe.container.show() == ErrorCode::SUCCESS);
        VF_CHECK(probe.launch.disable() == ErrorCode::SUCCESS);
        VF_CHECK(acquire(probe, probe.agent, query) &&
                 query.click_targets.empty());
        VF_CHECK(no_effect(
            probe, probe.agent, click(query.snapshot, probe.target, 4),
            InteractionStatus::UNAVAILABLE, InteractionStatus::DENIED));
        VF_CHECK(probe.launch.enable() == ErrorCode::SUCCESS);

        VF_CHECK(acquire(probe, probe.agent, query));
        auto stale = click(query.snapshot, probe.target, 5);
        VF_CHECK(probe.window.detach(probe.launch) == ErrorCode::SUCCESS);
        VF_CHECK(probe.window.attach(probe.launch, probe.container) ==
                 ErrorCode::SUCCESS);
        VF_CHECK(no_effect(probe, probe.agent, stale, InteractionStatus::STALE,
                           InteractionStatus::UNAVAILABLE));
        ObservationSnapshot current;
        VF_CHECK(probe.window.observation_snapshot(current) ==
                 ErrorCode::SUCCESS);
        const auto replacement = named_control(current, "button", "Launch");
        VF_CHECK(replacement != probe.target &&
                 replacement != OBSERVATION_ROOT);
        stale.expected_revision = current.revision;
        VF_CHECK(no_effect(probe, probe.agent, stale,
                           InteractionStatus::UNAVAILABLE,
                           InteractionStatus::DENIED));
        VF_CHECK(probe.window.close() == ErrorCode::SUCCESS);
        VF_CHECK(probe.window.wait_closed() == ErrorCode::SUCCESS);
        VF_CHECK(probe.window.interact(probe.agent, stale, query) ==
                 ErrorCode::WINDOW_CLOSING);
        VF_CHECK(probe.window.destruct() == ErrorCode::SUCCESS);
        VF_CHECK(probe.window.interact(probe.agent, {}, query) ==
                 ErrorCode::NOT_CONSTRUCTED);
        // A new runtime may reuse the numerical control ID and revision.
        // Its window identity must still defeat a replay from the old one.
        VF_CHECK(probe.window.construct() == ErrorCode::SUCCESS &&
                 probe.window.attach(probe.launch) == ErrorCode::SUCCESS);
        VF_CHECK(probe.window.observation_snapshot(current) ==
                 ErrorCode::SUCCESS);
        auto old_window = click(current, current.controls.front().identity, 6);
        old_window.window = stale.window;
        auto new_access = probe.agent;
        new_access.policy.visible_controls.clear();
        new_access.click_targets = {old_window.identity};
        VF_CHECK(no_effect(probe, new_access, old_window,
                           InteractionStatus::UNAVAILABLE));
        VF_CHECK(probe.window.destruct() == ErrorCode::SUCCESS);
        VF_CHECK(probe.launch.count.load() == 0);
        return true;
    }

    bool compete(Fixture& probe, const InteractionAccess& first_access,
                 const InteractionRequest& first_request,
                 const InteractionAccess& second_access,
                 const InteractionRequest& second_request,
                 InteractionResult& first_result,
                 InteractionResult& second_result) {
        ErrorCode first_error = ErrorCode::INVALID_STATE;
        ErrorCode second_error = ErrorCode::INVALID_STATE;
        std::atomic<bool> start{false};
        std::thread first([&] {
            while (!start.load()) {
                std::this_thread::yield();
            }
            first_error = probe.window.interact(first_access, first_request,
                                                first_result);
        });
        std::thread second([&] {
            start.store(true);
            second_error = probe.window.interact(second_access, second_request,
                                                 second_result);
        });
        first.join();
        second.join();
        VF_CHECK(first_error == ErrorCode::SUCCESS &&
                 second_error == ErrorCode::SUCCESS);
        return true;
    }

    bool races() {
        Fixture probe;
        VF_CHECK(probe.start());
        InteractionResult query;
        VF_CHECK(acquire(probe, probe.controller, query));
        auto request = click(query.snapshot, probe.target, 1);
        InteractionResult left;
        InteractionResult right;
        VF_CHECK(compete(probe, probe.controller, request, probe.controller,
                         request, left, right));
        const auto& applied =
            left.status == InteractionStatus::APPLIED ? left : right;
        const auto& duplicate = &applied == &left ? right : left;
        VF_CHECK(applied.status == InteractionStatus::APPLIED &&
                 (duplicate.status == InteractionStatus::APPLIED ||
                  duplicate.status == InteractionStatus::PENDING) &&
                 probe.launch.count.load() == 1);
        if (duplicate.status == InteractionStatus::APPLIED) {
            VF_CHECK(duplicate.action_revision == applied.action_revision &&
                     duplicate.result_revision == applied.result_revision);
        }
        auto receipt = request;
        receipt.kind = InteractionKind::RECEIPT;
        InteractionResult observed;
        VF_CHECK(probe.window.interact(probe.controller, receipt, observed) ==
                     ErrorCode::SUCCESS &&
                 observed.status == InteractionStatus::APPLIED &&
                 observed.action_revision == applied.action_revision &&
                 observed.result_revision == applied.result_revision);
        VF_CHECK(click_appears_in_log(probe, request.expected_revision,
                                      "Controller callback", &applied));

        VF_CHECK(acquire(probe, probe.agent, query));
        auto next_controller = click(query.snapshot, probe.target, 2);
        const auto agent = click(query.snapshot, probe.target, 1);
        VF_CHECK(compete(probe, probe.controller, next_controller, probe.agent,
                         agent, left, right));
        VF_CHECK((left.status == InteractionStatus::APPLIED &&
                  right.status == InteractionStatus::STALE) ||
                 (left.status == InteractionStatus::STALE &&
                  right.status == InteractionStatus::APPLIED));
        VF_CHECK(probe.launch.count.load() == 2);

        // Move the controller's retained receipt forward deliberately.
        VF_CHECK(acquire(probe, probe.controller, query));
        next_controller = click(query.snapshot, probe.target, 3);
        VF_CHECK(probe.window.interact(probe.controller, next_controller,
                                       left) == ErrorCode::SUCCESS &&
                 left.status == InteractionStatus::APPLIED &&
                 probe.launch.count.load() == 3);
        request.kind = InteractionKind::RECEIPT;
        VF_CHECK(no_effect(probe, probe.controller, request,
                           InteractionStatus::UNKNOWN));
        request.kind = InteractionKind::INVOKE;
        request.expected_revision = left.result_revision;
        VF_CHECK(no_effect(probe, probe.controller, request,
                           InteractionStatus::UNKNOWN));
        VF_CHECK(probe.window.destruct() == ErrorCode::SUCCESS);
        return true;
    }
}  // namespace

int main() {
    return live_permission() && sources_and_receipts() &&
                   policy_and_lifecycle() && races()
               ? 0
               : 1;
}
