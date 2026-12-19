// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <string>
#include <vector>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    struct Probe final : view_ferry::Control {};

    const view_ferry::ObservationProperty* find_property(
        const view_ferry::ObservationControl& control, const char* name) {
        for (const auto& property : control.properties) {
            if (property.name == name) {
                return &property;
            }
        }
        return nullptr;
    }
}

int main() {
    using namespace view_ferry;
    Probe probe;
    MainWindows window;
    ObservationSnapshot snapshot;
    std::vector<ObservationChange> changes;

    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 0 && snapshot.controls.empty());
    VF_CHECK(window.attach(probe) == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 7 && snapshot.controls.size() == 1 &&
             snapshot.controls[0].identity == 1 &&
             snapshot.controls[0].parent == OBSERVATION_ROOT &&
             snapshot.controls[0].type == "control" &&
             snapshot.controls[0].properties.size() == 6 &&
             find_property(snapshot.controls[0], "x")->value == "0" &&
             find_property(snapshot.controls[0], "y")->value == "0" &&
             find_property(snapshot.controls[0], "width")->value == "1" &&
             find_property(snapshot.controls[0], "height")->value == "1" &&
             find_property(snapshot.controls[0], "visible")->value == "true" &&
             find_property(snapshot.controls[0], "enabled")->value == "true");
    VF_CHECK(window.observation_changes(0, changes) == ErrorCode::SUCCESS &&
             changes.size() == 7 && changes[0].kind == ObservationChangeKind::ADD &&
             changes[0].identity == 1 && changes[0].revision == 1 &&
             changes[1].property_name == "x" && changes[6].property_name == "enabled");
    VF_CHECK(probe.set_position({10, 20}) == ErrorCode::SUCCESS &&
             probe.set_size({30, 40}) == ErrorCode::SUCCESS &&
             probe.hide() == ErrorCode::SUCCESS &&
             probe.disable() == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 13 &&
             find_property(snapshot.controls[0], "x")->value == "10" &&
             find_property(snapshot.controls[0], "y")->value == "20" &&
             find_property(snapshot.controls[0], "width")->value == "30" &&
             find_property(snapshot.controls[0], "height")->value == "40" &&
             find_property(snapshot.controls[0], "visible")->value == "false" &&
             find_property(snapshot.controls[0], "enabled")->value == "false");
    VF_CHECK(window.observation_changes(7, changes) == ErrorCode::SUCCESS &&
             changes.size() == 6 && changes[0].revision == 8 &&
             changes[0].property_name == "x" &&
             changes[5].revision == 13 &&
             changes[5].property_name == "enabled");
    VF_CHECK(window.observation_changes(13, changes) == ErrorCode::SUCCESS &&
             changes.empty());

    VF_CHECK(window.detach(probe) == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_changes(13, changes) == ErrorCode::SUCCESS &&
             changes.size() == 1 && changes[0].kind == ObservationChangeKind::REMOVE &&
             changes[0].identity == 1 && changes[0].revision == 14);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 14 && snapshot.controls.empty());

    VF_CHECK(window.attach(probe) == ErrorCode::SUCCESS);
    VF_CHECK(window.close() == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 22 && snapshot.controls.empty());
    VF_CHECK(window.observation_changes(14, changes) == ErrorCode::SUCCESS &&
             changes.size() == 8 && changes[0].kind == ObservationChangeKind::ADD &&
             changes[0].identity == 2 && changes[7].kind == ObservationChangeKind::REMOVE &&
             changes[7].identity == 2);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
