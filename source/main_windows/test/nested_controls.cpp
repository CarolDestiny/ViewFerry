// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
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
    Probe child;
    Probe parent;
    MainWindows window;
    ObservationSnapshot snapshot;

    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(child, parent) == ErrorCode::INVALID_STATE);
    VF_CHECK(window.attach(parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(child, parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.controls.size() == 2 &&
             snapshot.controls[0].identity == 1 &&
             snapshot.controls[0].parent == OBSERVATION_ROOT &&
             snapshot.controls[1].identity == 2 &&
             snapshot.controls[1].parent == 1);
    VF_CHECK(window.detach(parent) == ErrorCode::INVALID_STATE);
    VF_CHECK(window.detach(child) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(child) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
