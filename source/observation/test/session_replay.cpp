// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <string>
#include <vector>

#include <view_ferry/observation.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    const view_ferry::ObservationProperty* find_property(
        const view_ferry::ObservationControl& control,
        const std::string& name) noexcept {
        for (const auto& property : control.properties) {
            if (property.name == name) {
                return &property;
            }
        }
        return nullptr;
    }

    const view_ferry::ObservationControl* find_control(
        const view_ferry::ObservationSnapshot& snapshot,
        view_ferry::ObservationIdentity identity) noexcept {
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
    ObservationReplica replica;
    ObservationIdentity button = OBSERVATION_ROOT;
    ObservationChange change;
    ObservationSnapshot baseline;
    ObservationRevision cursor = 0;

    VF_CHECK(host.attach(OBSERVATION_ROOT, "button", button, change) ==
             ErrorCode::SUCCESS);
    VF_CHECK(host.subscribe(baseline, cursor) == ErrorCode::SUCCESS &&
             cursor == baseline.revision && cursor == 1);

    VF_CHECK(host.set_property(button, "text", "one", change) ==
             ErrorCode::SUCCESS && change.revision == 2);
    VF_CHECK(host.set_property(button, "text", "two", change) ==
             ErrorCode::SUCCESS && change.revision == 3);

    std::vector<ObservationChange> published;
    VF_CHECK(host.changes_since(cursor, published) == ErrorCode::SUCCESS &&
             published.size() == 2 && published[0].revision == 2 &&
             published[1].revision == 3);

    VF_CHECK(replica.apply_snapshot(baseline) == ErrorCode::SUCCESS &&
             replica.revision() == 1);
    VF_CHECK(replica.apply_change(published[0]) == ErrorCode::SUCCESS &&
             replica.apply_change(published[1]) == ErrorCode::SUCCESS &&
             replica.revision() == 3);
    ObservationSnapshot replayed;
    VF_CHECK(replica.snapshot(replayed) == ErrorCode::SUCCESS);
    const auto* replayed_button = find_control(replayed, button);
    VF_CHECK(replayed_button != nullptr &&
             find_property(*replayed_button, "text") != nullptr &&
             find_property(*replayed_button, "text")->value == "two");

    ObservationReplica gapped;
    VF_CHECK(gapped.apply_snapshot(baseline) == ErrorCode::SUCCESS &&
             gapped.apply_change(published[1]) == ErrorCode::INVALID_STATE &&
             gapped.revision() == 1);

    ObservationSnapshot recovery;
    VF_CHECK(host.snapshot(recovery) == ErrorCode::SUCCESS &&
             recovery.revision == 3 && recovery.controls.size() == 1);
    VF_CHECK(gapped.apply_snapshot(recovery) == ErrorCode::SUCCESS &&
             gapped.revision() == 3);
    VF_CHECK(gapped.snapshot(replayed) == ErrorCode::SUCCESS);
    const auto* recovered_button = find_control(replayed, button);
    VF_CHECK(recovered_button != nullptr &&
             find_property(*recovered_button, "text") != nullptr &&
             find_property(*recovered_button, "text")->value == "two");
    return 0;
}
