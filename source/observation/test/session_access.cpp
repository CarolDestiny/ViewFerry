// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <vector>
#include <view_ferry/observation_interaction.hpp>
#include <view_ferry/observation_session.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

struct RecordingActionHandler final : view_ferry::ObservationActionHandler {
    view_ferry::ErrorCode result = view_ferry::ErrorCode::SUCCESS;
    int calls = 0;
    view_ferry::ObservationIdentity identity = view_ferry::OBSERVATION_ROOT;
    std::string action;

    view_ferry::ErrorCode on_action(view_ferry::ObservationIdentity value,
                                    const std::string& name) noexcept override {
        ++calls;
        identity = value;
        action = name;
        return result;
    }
};

int main() {
    using namespace view_ferry;
    ObservationSnapshot source;
    source.window = 7;
    source.revision = 12;
    source.controls.push_back({1, OBSERVATION_ROOT, "panel", {}});
    source.controls.push_back({2, 1, "button", {{"text", "Run"}}});
    source.controls.push_back({3, 1, "secret", {{"text", "Hidden"}}});

    ObservationSnapshot result;
    result.window = 99;
    result.controls.push_back({9, OBSERVATION_ROOT, "old", {}});
    ObservationSessionAccessPolicy disabled;
    VF_CHECK(observation_session_filter_snapshot(source, disabled, result) ==
             ErrorCode::SUCCESS);
    VF_CHECK(result.window == 7 && result.revision == 12 &&
             result.controls.empty());

    ObservationSessionAccessPolicy selected;
    selected.sharing_enabled = true;
    selected.visible_controls.push_back(2);
    VF_CHECK(observation_session_filter_snapshot(source, selected, result) ==
             ErrorCode::SUCCESS);
    VF_CHECK(result.controls.size() == 2 && result.controls[0].identity == 1 &&
             result.controls[1].identity == 2 &&
             result.controls[1].properties[0].value == "Run");

    InteractionResult query;
    query.snapshot = result;
    query.click_targets.push_back(2);
    VF_CHECK(!query.can_click(2) && !query.find_unique("button", "Run"));
    query.status = InteractionStatus::SNAPSHOT;
    VF_CHECK(query.can_click(2) && !query.can_click(1) &&
             !query.can_click(OBSERVATION_ROOT));
    VF_CHECK(query.find_unique("button", "Run") == 2 &&
             !query.find_unique("panel", "Run") &&
             !query.find_unique("secret", "Hidden") &&
             !query.find_unique("button", ""));
    query.snapshot.controls.push_back({4, 1, "button", {{"text", "Run"}}});
    VF_CHECK(!query.find_unique("button", "Run"));
    selected.hidden_properties.push_back("text");
    VF_CHECK(observation_session_filter_snapshot(
                 source, selected, query.snapshot) == ErrorCode::SUCCESS &&
             !query.find_unique("button", "Run"));
    selected.hidden_properties.clear();

    selected.visible_controls.clear();
    VF_CHECK(observation_session_filter_snapshot(source, selected, result) ==
             ErrorCode::SUCCESS);
    VF_CHECK(result.controls.size() == 3);

    ObservationSessionAccessPolicy invalid = selected;
    invalid.visible_controls.push_back(OBSERVATION_ROOT);
    const auto previous = result;
    VF_CHECK(observation_session_filter_snapshot(source, invalid, result) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(result.controls.size() == previous.controls.size() &&
             result.window == previous.window);

    invalid.visible_controls.clear();
    invalid.visible_controls.push_back(2);
    invalid.visible_controls.push_back(2);
    VF_CHECK(observation_session_filter_snapshot(source, invalid, result) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(result.controls.size() == previous.controls.size());

    invalid.visible_controls.clear();
    invalid.visible_controls.push_back(42);
    VF_CHECK(observation_session_filter_snapshot(source, invalid, result) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(result.controls.size() == previous.controls.size());

    ObservationSnapshot cycle = source;
    cycle.controls[0].parent = 3;
    VF_CHECK(observation_session_filter_snapshot(cycle, selected, result) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(result.controls.size() == previous.controls.size() &&
             result.window == previous.window);
    cycle.controls[0].parent = cycle.controls[0].identity;
    VF_CHECK(observation_session_filter_snapshot(cycle, selected, result) ==
             ErrorCode::INVALID_ARGUMENT);

    VF_CHECK(!observation_session_role_can_act(
        ObservationSessionClientRole::READ_ONLY));
    VF_CHECK(observation_session_role_can_act(
        ObservationSessionClientRole::CONTROLLER));

    ObservationChange visible_change;
    visible_change.window = 7;
    visible_change.revision = 13;
    visible_change.kind = ObservationChangeKind::PROPERTY;
    visible_change.identity = 2;
    visible_change.property_name = "text";
    visible_change.property_value = "Go";
    std::vector<ObservationChange> changes;
    changes.push_back(visible_change);
    ObservationSessionAccessPolicy visible_button;
    visible_button.sharing_enabled = true;
    visible_button.visible_controls.push_back(2);
    std::vector<ObservationChange> filtered;
    VF_CHECK(observation_session_filter_changes(source, changes, visible_button,
                                                filtered) == ErrorCode::SUCCESS);
    VF_CHECK(filtered.size() == 1 && filtered[0].revision == 13);

    ObservationSessionAccessPolicy hidden_property = visible_button;
    hidden_property.hidden_properties.push_back("text");
    ObservationSnapshot hidden_snapshot;
    VF_CHECK(observation_session_filter_snapshot(source, hidden_property,
                                                 hidden_snapshot) ==
                 ErrorCode::SUCCESS &&
             hidden_snapshot.controls.size() == 2 &&
             hidden_snapshot.controls[1].properties.empty());
    std::vector<ObservationChange> hidden_property_changes;
    hidden_property_changes.push_back(visible_change);
    VF_CHECK(observation_session_filter_changes(
                 source, hidden_property_changes, hidden_property, filtered) ==
             ErrorCode::INVALID_STATE && filtered.size() == 1 &&
             filtered[0].revision == 13);

    ObservationChange hidden_change = visible_change;
    hidden_change.revision = 14;
    hidden_change.identity = 3;
    hidden_change.property_value = "still hidden";
    changes.push_back(hidden_change);
    const auto previous_changes = filtered;
    VF_CHECK(observation_session_filter_changes(source, changes, visible_button,
                                                filtered) ==
             ErrorCode::INVALID_STATE);
    VF_CHECK(filtered.size() == previous_changes.size() &&
             filtered[0].revision == previous_changes[0].revision);

    ObservationSessionAccessPolicy sharing_off;
    VF_CHECK(observation_session_filter_changes(source, changes, sharing_off,
                                                filtered) == ErrorCode::SUCCESS);
    VF_CHECK(filtered.empty());

    ObservationHost host;
    ObservationIdentity panel_identity = OBSERVATION_ROOT;
    ObservationChange host_change;
    VF_CHECK(host.attach(OBSERVATION_ROOT, "panel", panel_identity,
                         host_change) == ErrorCode::SUCCESS);
    ObservationIdentity button_identity = OBSERVATION_ROOT;
    VF_CHECK(host.attach(panel_identity, "button", button_identity,
                         host_change) == ErrorCode::SUCCESS);
    VF_CHECK(host.set_property(button_identity, "secret", "value",
                               host_change) == ErrorCode::SUCCESS);
    ObservationSessionAccessPolicy host_policy;
    host_policy.sharing_enabled = true;
    host_policy.visible_controls.push_back(button_identity);
    ObservationSnapshot subscribed;
    ObservationRevision cursor = 0;
    VF_CHECK(observation_session_subscribe(host, host_policy, subscribed,
                                           cursor) == ErrorCode::SUCCESS);
    VF_CHECK(cursor == host.revision() && subscribed.controls.size() == 2 &&
             subscribed.controls[0].identity == panel_identity &&
             subscribed.controls[1].identity == button_identity);
    ObservationSessionAccessPolicy hidden_host_policy = host_policy;
    hidden_host_policy.hidden_properties.push_back("secret");
    ObservationSnapshot hidden_subscribed;
    ObservationRevision hidden_cursor = 0;
    VF_CHECK(observation_session_subscribe(host, hidden_host_policy,
                                           hidden_subscribed, hidden_cursor) ==
                 ErrorCode::SUCCESS &&
             hidden_subscribed.controls.size() == 2 &&
             hidden_subscribed.controls[1].properties.empty());

    ObservationSessionActionRequest request;
    request.role = ObservationSessionClientRole::READ_ONLY;
    request.window = 7;
    request.expected_revision = source.revision;
    request.identity = 2;
    request.action = "click";
    ObservationSessionActionDecision decision;
    VF_CHECK(observation_session_decide_action(request, source, visible_button,
                                               decision) == ErrorCode::SUCCESS);
    VF_CHECK(!decision.accepted &&
             decision.rejection == ObservationSessionActionRejection::READ_ONLY);

    request.role = ObservationSessionClientRole::CONTROLLER;
    VF_CHECK(observation_session_decide_action(request, source, visible_button,
                                               decision) == ErrorCode::SUCCESS);
    VF_CHECK(decision.accepted &&
             decision.rejection == ObservationSessionActionRejection::NONE);

    request.identity = 3;
    VF_CHECK(observation_session_decide_action(request, source, visible_button,
                                               decision) == ErrorCode::SUCCESS);
    VF_CHECK(!decision.accepted &&
             decision.rejection ==
                 ObservationSessionActionRejection::TARGET_NOT_VISIBLE);

    request.identity = 2;
    request.window = 99;
    VF_CHECK(observation_session_decide_action(request, source, visible_button,
                                               decision) == ErrorCode::SUCCESS);
    VF_CHECK(!decision.accepted &&
             decision.rejection ==
                 ObservationSessionActionRejection::WINDOW_UNAVAILABLE);

    ObservationSnapshot host_snapshot;
    VF_CHECK(host.snapshot(host_snapshot) == ErrorCode::SUCCESS);
    ObservationSessionActionRequest host_request;
    host_request.role = ObservationSessionClientRole::CONTROLLER;
    host_request.window = host_snapshot.window;
    host_request.expected_revision = host_snapshot.revision;
    host_request.identity = button_identity;
    host_request.action = "click";
    ObservationChange action_change;
    action_change.revision = 99;
    action_change.action = "sentinel";
    const auto action_before = host.revision();
    VF_CHECK(observation_session_execute_action(
                 host, host_request, host_policy, decision, action_change) ==
             ErrorCode::SUCCESS);
    VF_CHECK(decision.accepted && host.revision() == action_before + 1 &&
             action_change.kind == ObservationChangeKind::ACTION &&
             action_change.action == "click");

    RecordingActionHandler handler;
    VF_CHECK(observation_session_notify_action(action_change, handler) ==
             ErrorCode::SUCCESS);
    VF_CHECK(handler.calls == 1 && handler.identity == button_identity &&
             handler.action == "click");
    ObservationChange invalid_action = action_change;
    invalid_action.kind = ObservationChangeKind::PROPERTY;
    VF_CHECK(observation_session_notify_action(invalid_action, handler) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(handler.calls == 1);
    handler.result = ErrorCode::INVALID_STATE;
    VF_CHECK(observation_session_notify_action(action_change, handler) ==
             ErrorCode::INVALID_STATE);
    VF_CHECK(handler.calls == 2);

    ObservationSessionActionDispatchResult dispatch;
    dispatch.invoked = true;
    dispatch.callback_error = ErrorCode::INVALID_ARGUMENT;
    handler.result = ErrorCode::SUCCESS;
    VF_CHECK(observation_session_notify_action(action_change, handler,
                                               dispatch) ==
             ErrorCode::SUCCESS);
    VF_CHECK(dispatch.invoked &&
             dispatch.callback_error == ErrorCode::SUCCESS &&
             handler.calls == 3);
    const auto committed_revision = action_change.revision;
    const auto committed_action = action_change.action;
    handler.result = ErrorCode::INVALID_STATE;
    VF_CHECK(observation_session_notify_action(action_change, handler,
                                               dispatch) ==
             ErrorCode::INVALID_STATE);
    VF_CHECK(dispatch.invoked &&
             dispatch.callback_error == ErrorCode::INVALID_STATE &&
             action_change.revision == committed_revision &&
             action_change.action == committed_action && handler.calls == 4);
    ObservationSessionActionDispatchResult unchanged;
    unchanged.invoked = true;
    unchanged.callback_error = ErrorCode::OUT_OF_MEMORY;
    VF_CHECK(observation_session_notify_action(invalid_action, handler,
                                               unchanged) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(unchanged.invoked &&
             unchanged.callback_error == ErrorCode::OUT_OF_MEMORY &&
             handler.calls == 4);

    handler.result = ErrorCode::SUCCESS;
    ObservationSessionActionDispatchResult repeated_dispatch;
    VF_CHECK(observation_session_notify_action(action_change, handler,
                                               repeated_dispatch) ==
             ErrorCode::SUCCESS);
    VF_CHECK(repeated_dispatch.invoked &&
             repeated_dispatch.callback_error == ErrorCode::SUCCESS &&
             handler.calls == 5 && handler.identity == button_identity &&
             handler.action == committed_action);

    const auto committed_action_revision = action_change.revision;
    const auto before_later_change = host.revision();
    ObservationIdentity later_identity = OBSERVATION_ROOT;
    VF_CHECK(host.attach(OBSERVATION_ROOT, "later", later_identity,
                         host_change) == ErrorCode::SUCCESS);
    VF_CHECK(before_later_change == committed_action_revision &&
             host.revision() == before_later_change + 1);
    const auto after_later_change = host.revision();
    ObservationSessionActionDispatchResult delayed_dispatch;
    VF_CHECK(observation_session_notify_action(action_change, handler,
                                               delayed_dispatch) ==
             ErrorCode::SUCCESS);
    VF_CHECK(delayed_dispatch.invoked &&
             delayed_dispatch.callback_error == ErrorCode::SUCCESS &&
             handler.calls == 6 &&
             action_change.revision == committed_action_revision &&
             action_change.action == committed_action &&
             host.revision() == after_later_change);

    ObservationIdentity secret_identity = OBSERVATION_ROOT;
    VF_CHECK(host.attach(OBSERVATION_ROOT, "secret", secret_identity,
                         host_change) == ErrorCode::SUCCESS);
    host_request.role = ObservationSessionClientRole::READ_ONLY;
    host_request.identity = secret_identity;
    action_change.revision = 100;
    action_change.action = "sentinel";
    const auto rejected_before = host.revision();
    VF_CHECK(observation_session_execute_action(
                 host, host_request, host_policy, decision, action_change) ==
             ErrorCode::SUCCESS);
    VF_CHECK(!decision.accepted &&
             decision.rejection == ObservationSessionActionRejection::READ_ONLY &&
             host.revision() == rejected_before && action_change.revision == 100 &&
             action_change.action == "sentinel");

    host_request.role = ObservationSessionClientRole::CONTROLLER;
    host_request.expected_revision = rejected_before;
    VF_CHECK(observation_session_execute_action(
                 host, host_request, host_policy, decision, action_change) ==
             ErrorCode::SUCCESS);
    VF_CHECK(!decision.accepted &&
             decision.rejection ==
                 ObservationSessionActionRejection::TARGET_NOT_VISIBLE &&
             host.revision() == rejected_before);

    host_request.identity = button_identity;
    host_request.expected_revision = action_before;
    action_change.revision = 101;
    action_change.action = "sentinel";
    const auto stale_before = host.revision();
    VF_CHECK(observation_session_execute_action(
                 host, host_request, host_policy, decision, action_change) ==
             ErrorCode::SUCCESS);
    VF_CHECK(!decision.accepted &&
             decision.rejection == ObservationSessionActionRejection::STALE_STATE &&
             host.revision() == stale_before && action_change.revision == 101 &&
             action_change.action == "sentinel");

    VF_CHECK(host.detach(secret_identity, host_change) == ErrorCode::SUCCESS);
    ObservationSnapshot after_detach;
    VF_CHECK(host.snapshot(after_detach) == ErrorCode::SUCCESS);
    host_request.identity = secret_identity;
    host_request.expected_revision = after_detach.revision;
    action_change.revision = 102;
    action_change.action = "sentinel";
    const auto unavailable_before = host.revision();
    VF_CHECK(observation_session_execute_action(
                 host, host_request, host_policy, decision, action_change) ==
             ErrorCode::SUCCESS);
    VF_CHECK(!decision.accepted &&
             decision.rejection ==
                 ObservationSessionActionRejection::TARGET_UNAVAILABLE &&
             host.revision() == unavailable_before &&
             action_change.revision == 102 && action_change.action == "sentinel");

    host_request.connection_state = ObservationSessionConnectionState::CLOSED;
    host_request.identity = button_identity;
    host_request.expected_revision = after_detach.revision;
    action_change.revision = 103;
    action_change.action = "sentinel";
    const auto closed_before = host.revision();
    VF_CHECK(observation_session_execute_action(
                 host, host_request, host_policy, decision, action_change) ==
             ErrorCode::SUCCESS);
    VF_CHECK(!decision.accepted &&
             decision.rejection ==
                 ObservationSessionActionRejection::CONNECTION_CLOSED &&
             host.revision() == closed_before && action_change.revision == 103 &&
             action_change.action == "sentinel");

    ObservationSessionQueryRequest query_request;
    query_request.window = after_detach.window;
    query_request.identity = button_identity;
    ObservationSessionQueryResult query_result;
    VF_CHECK(observation_session_query_control(host, query_request, host_policy,
                                               query_result) ==
                 ErrorCode::SUCCESS &&
             query_result.found && query_result.rejection ==
                                       ObservationSessionQueryRejection::NONE &&
             query_result.control.identity == button_identity &&
             query_result.control.type == "button");
    VF_CHECK(observation_session_query_control(host, query_request,
                                               hidden_host_policy,
                                               query_result) ==
                 ErrorCode::SUCCESS && query_result.found &&
             query_result.control.properties.empty());
    query_request.connection_state = ObservationSessionConnectionState::CLOSED;
    query_result.found = true;
    query_result.control.type = "sentinel";
    VF_CHECK(observation_session_query_control(host, query_request, host_policy,
                                               query_result) ==
                 ErrorCode::SUCCESS && !query_result.found &&
             query_result.rejection ==
                 ObservationSessionQueryRejection::CONNECTION_CLOSED &&
             query_result.control.type.empty());

    host_request.connection_state = ObservationSessionConnectionState::OPEN;
    host_request.role = ObservationSessionClientRole::CONTROLLER;
    host_request.window = after_detach.window;
    host_request.expected_revision = host.revision();
    host_request.identity = button_identity;
    host_request.action = "click";
    handler.result = ErrorCode::INVALID_STATE;
    ObservationSessionActionResult structured_result;
    const auto structured_before = host.revision();
    VF_CHECK(observation_session_execute_action(
                 host, host_request, host_policy, handler,
                 structured_result) == ErrorCode::INVALID_STATE &&
             structured_result.decision.accepted &&
             structured_result.recorded && structured_result.dispatch.invoked &&
             structured_result.dispatch.callback_error ==
                 ErrorCode::INVALID_STATE &&
             structured_result.change.kind == ObservationChangeKind::ACTION &&
             host.revision() == structured_before + 1);

    host_request.role = ObservationSessionClientRole::READ_ONLY;
    host_request.expected_revision = host.revision();
    handler.calls = 0;
    structured_result.recorded = true;
    VF_CHECK(observation_session_execute_action(
                 host, host_request, host_policy, handler,
                 structured_result) == ErrorCode::SUCCESS &&
             !structured_result.decision.accepted &&
             !structured_result.recorded && !structured_result.dispatch.invoked &&
             structured_result.decision.rejection ==
                 ObservationSessionActionRejection::READ_ONLY &&
             handler.calls == 0 && host.revision() == structured_before + 1);

    ObservationSessionAccessPolicy forbidden_policy = host_policy;
    forbidden_policy.forbidden_actions.push_back("click");
    host_request.role = ObservationSessionClientRole::CONTROLLER;
    host_request.expected_revision = host.revision();
    structured_result.recorded = true;
    handler.calls = 0;
    const auto forbidden_before = host.revision();
    VF_CHECK(observation_session_execute_action(
                 host, host_request, forbidden_policy, handler,
                 structured_result) == ErrorCode::SUCCESS &&
             !structured_result.decision.accepted &&
             structured_result.decision.rejection ==
                 ObservationSessionActionRejection::ACTION_NOT_ALLOWED &&
             !structured_result.recorded && !structured_result.dispatch.invoked &&
             handler.calls == 0 && host.revision() == forbidden_before);

    host_request.action = "focus";
    host_request.expected_revision = host.revision();
    structured_result.recorded = true;
    const auto focus_before = host.revision();
    VF_CHECK(observation_session_execute_action(
                 host, host_request, host_policy, handler,
                 structured_result) == ErrorCode::SUCCESS &&
             !structured_result.decision.accepted &&
             structured_result.decision.rejection ==
                 ObservationSessionActionRejection::ACTION_NOT_ALLOWED &&
             !structured_result.recorded && host.revision() == focus_before);

    host_request.action = "set_text";
    host_request.expected_revision = host.revision();
    structured_result.recorded = true;
    const auto text_edit_before = host.revision();
    VF_CHECK(observation_session_execute_action(
                 host, host_request, host_policy, handler,
                 structured_result) == ErrorCode::SUCCESS &&
             !structured_result.decision.accepted &&
             structured_result.decision.rejection ==
                 ObservationSessionActionRejection::ACTION_NOT_ALLOWED &&
             !structured_result.recorded && host.revision() == text_edit_before);

    host_request.action = "click";
    host_request.host_state = ObservationSessionHostLifecycleState::CLOSED;
    host_request.expected_revision = host.revision();
    structured_result.recorded = true;
    const auto host_closed_before = host.revision();
    VF_CHECK(observation_session_execute_action(
                 host, host_request, host_policy, handler,
                 structured_result) == ErrorCode::SUCCESS &&
             !structured_result.decision.accepted &&
             structured_result.decision.rejection ==
                 ObservationSessionActionRejection::HOST_CLOSED &&
             !structured_result.recorded && host.revision() == host_closed_before);
    return 0;
}
