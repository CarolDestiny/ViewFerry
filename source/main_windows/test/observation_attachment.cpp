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
}

int main() {
    using namespace view_ferry;
    MainWindows window;
    Probe probe;
    ObservationSnapshot snapshot;
    std::vector<ObservationChange> changes;

    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 0 && snapshot.controls.empty());
    VF_CHECK(window.attach(probe) == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 1 && snapshot.controls.size() == 1 &&
             snapshot.controls[0].identity == 1 &&
             snapshot.controls[0].parent == OBSERVATION_ROOT &&
             snapshot.controls[0].type == "control");
    VF_CHECK(window.observation_changes(0, changes) == ErrorCode::SUCCESS &&
             changes.size() == 1 && changes[0].kind == ObservationChangeKind::ADD &&
             changes[0].identity == 1 && changes[0].revision == 1);
    VF_CHECK(window.observation_changes(1, changes) == ErrorCode::SUCCESS &&
             changes.empty());

    VF_CHECK(window.detach(probe) == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_changes(1, changes) == ErrorCode::SUCCESS &&
             changes.size() == 1 && changes[0].kind == ObservationChangeKind::REMOVE &&
             changes[0].identity == 1 && changes[0].revision == 2);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 2 && snapshot.controls.empty());

    VF_CHECK(window.attach(probe) == ErrorCode::SUCCESS);
    VF_CHECK(window.close() == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 4 && snapshot.controls.empty());
    VF_CHECK(window.observation_changes(2, changes) == ErrorCode::SUCCESS &&
             changes.size() == 2 && changes[0].kind == ObservationChangeKind::ADD &&
             changes[0].identity == 2 && changes[1].kind == ObservationChangeKind::REMOVE &&
             changes[1].identity == 2);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
