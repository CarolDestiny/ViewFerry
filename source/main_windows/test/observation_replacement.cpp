// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <vector>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    struct Probe final : view_ferry::Button {
        HWND child = nullptr;
        unsigned clicks = 0;

    protected:
        void on_focus_gained() noexcept override { child = GetFocus(); }
        void on_click(const view_ferry::ButtonClickEvent&) noexcept override {
            ++clicks;
        }
    };
}

int main() {
    using namespace view_ferry;
    Probe first;
    Probe second;
    MainWindows window;
    ObservationSnapshot baseline;
    ObservationSnapshot current;
    ObservationReplica replica;
    ObservationRevision cursor = 0;
    std::vector<ObservationChange> changes;

    VF_CHECK(first.set_text("old") == ErrorCode::SUCCESS);
    VF_CHECK(second.set_text("new") == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS &&
             window.attach(first) == ErrorCode::SUCCESS &&
             window.show() == ErrorCode::SUCCESS &&
             first.focus() == ErrorCode::SUCCESS && first.child != nullptr);
    VF_CHECK(window.observation_subscribe(baseline, cursor) ==
                 ErrorCode::SUCCESS &&
             replica.apply_snapshot(baseline) == ErrorCode::SUCCESS);

    SendMessageW(first.child, WM_KEYDOWN, VK_SPACE, 0);
    SendMessageW(first.child, WM_KEYUP, VK_SPACE, 0);
    VF_CHECK(first.clicks == 1);
    VF_CHECK(window.detach(first) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(second) == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_changes(cursor, changes) == ErrorCode::SUCCESS &&
             !changes.empty() &&
             changes.front().kind == ObservationChangeKind::ACTION &&
             changes.front().identity == 1);

    std::vector<ObservationChange> dropped = changes;
    dropped.erase(dropped.begin());
    VF_CHECK(!dropped.empty() &&
             replica.apply_change(dropped.front()) == ErrorCode::INVALID_STATE);

    VF_CHECK(window.observation_snapshot(current) == ErrorCode::SUCCESS &&
             current.controls.size() == 1 && current.controls[0].identity == 2 &&
             replica.apply_snapshot(current) == ErrorCode::SUCCESS &&
             replica.revision() == current.revision);
    ObservationChange stale = changes.front();
    stale.window = current.window;
    stale.revision = current.revision + 1;
    VF_CHECK(replica.apply_change(stale) == ErrorCode::INVALID_STATE);
    VF_CHECK(second.clicks == 0);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
