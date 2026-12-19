// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <string>
#include <view_ferry/observation.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    const view_ferry::ObservationControl* find_control(
        const view_ferry::ObservationSnapshot& snapshot,
        view_ferry::ObservationIdentity identity) {
        for (const auto& control : snapshot.controls) {
            if (control.identity == identity) {
                return &control;
            }
        }
        return nullptr;
    }
}  // namespace

int main() {
    using namespace view_ferry;
    ObservationHost host;
    ObservationHost second_host;
    ObservationReplica replica;
    ObservationSnapshot snapshot;
    ObservationSnapshot second_snapshot;
    ObservationChange change;
    ObservationIdentity field = 0;
    ObservationIdentity button = 0;

    VF_CHECK(host.snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 0 && snapshot.controls.empty());
    VF_CHECK(second_host.snapshot(second_snapshot) == ErrorCode::SUCCESS &&
             second_snapshot.window != OBSERVATION_ROOT &&
             second_snapshot.window != snapshot.window);
    VF_CHECK(host.attach(OBSERVATION_ROOT, "text_edit", field, change) ==
                 ErrorCode::SUCCESS &&
             change.kind == ObservationChangeKind::ADD &&
             change.identity == field && change.revision == 1);
    VF_CHECK(host.attach(field, "button", button, change) ==
                 ErrorCode::SUCCESS &&
             change.parent == field && change.revision == 2);
    VF_CHECK(host.set_property(field, "text", "hello", change) ==
                 ErrorCode::SUCCESS &&
             change.revision == 3 && change.property_name == "text");
    VF_CHECK(
        host.record_action(button, "click", change) == ErrorCode::SUCCESS &&
        change.revision == 4 && change.kind == ObservationChangeKind::ACTION);
    VF_CHECK(host.snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 4 && snapshot.controls.size() == 2);
    ObservationSnapshot baseline;
    ObservationRevision cursor = 99;
    VF_CHECK(host.subscribe(baseline, cursor) == ErrorCode::SUCCESS &&
             cursor == 4 && baseline.revision == cursor &&
             baseline.controls.size() == 2);
    std::vector<ObservationChange> history;
    VF_CHECK(host.changes_since(2, history) == ErrorCode::SUCCESS &&
             history.size() == 2 && history[0].revision == 3 &&
             history[1].revision == 4);
    VF_CHECK(host.changes_since(5, history) == ErrorCode::INVALID_ARGUMENT &&
             history.size() == 2);
    VF_CHECK(replica.apply_snapshot(snapshot) == ErrorCode::SUCCESS &&
             replica.revision() == 4);
    ObservationIdentity other_control = 0;
    ObservationChange other_change;
    VF_CHECK(second_host.attach(OBSERVATION_ROOT, "button", other_control,
                                other_change) == ErrorCode::SUCCESS);
    VF_CHECK(second_host.set_property(other_control, "text", "stale",
                                      other_change) == ErrorCode::SUCCESS &&
             replica.apply_change(other_change) == ErrorCode::INVALID_STATE);

    VF_CHECK(host.set_property(field, "text", "world", change) ==
                 ErrorCode::SUCCESS &&
             change.revision == 5);
    VF_CHECK(replica.apply_change(change) == ErrorCode::SUCCESS &&
             replica.revision() == 5);
    VF_CHECK(replica.apply_change(change) == ErrorCode::SUCCESS &&
             replica.revision() == 5);
    VF_CHECK(replica.snapshot(snapshot) == ErrorCode::SUCCESS);
    const auto* field_state = find_control(snapshot, field);
    VF_CHECK(field_state != nullptr && field_state->properties.size() == 1 &&
             field_state->properties[0].value == "world");

    ObservationChange gap = change;
    gap.revision += 2;
    VF_CHECK(replica.apply_change(gap) == ErrorCode::INVALID_STATE &&
             replica.revision() == 5);
    VF_CHECK(host.detach(field, change) == ErrorCode::SUCCESS &&
             change.revision == 6);
    VF_CHECK(replica.apply_change(change) == ErrorCode::SUCCESS &&
             replica.revision() == 6);
    VF_CHECK(replica.snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.controls.empty());
    VF_CHECK(host.attach(99, "invalid", field, change) ==
             ErrorCode::INVALID_ARGUMENT);
    return 0;
}
