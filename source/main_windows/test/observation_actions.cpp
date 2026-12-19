// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <string>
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
            (void)set_text("clicked");
        }
    };
}

int main() {
    using namespace view_ferry;
    Probe button;
    MainWindows window;
    ObservationSnapshot snapshot;
    ObservationSnapshot baseline;
    ObservationReplica replica;
    ObservationRevision cursor = 0;
    std::vector<ObservationChange> changes;

    VF_CHECK(button.set_text("ready") == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(button) == ErrorCode::SUCCESS);
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    VF_CHECK(button.focus() == ErrorCode::SUCCESS && button.child != nullptr);
    VF_CHECK(window.observation_subscribe(baseline, cursor) ==
                 ErrorCode::SUCCESS &&
             cursor == 8 && baseline.revision == cursor &&
             baseline.controls.size() == 1 &&
             replica.apply_snapshot(baseline) == ErrorCode::SUCCESS);

    SendMessageW(button.child, WM_KEYDOWN, VK_SPACE, 0);
    SendMessageW(button.child, WM_KEYUP, VK_SPACE, 0);
    VF_CHECK(button.clicks == 1);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 10 &&
             snapshot.controls[0].properties.back().value == "clicked");
    VF_CHECK(window.observation_changes(8, changes) == ErrorCode::SUCCESS &&
             changes.size() == 2 &&
             changes[0].kind == ObservationChangeKind::ACTION &&
             changes[0].identity == 1 && changes[0].action == "click" &&
             changes[0].revision == 9 &&
             changes[1].kind == ObservationChangeKind::PROPERTY &&
             changes[1].property_name == "text" &&
             changes[1].property_value == "clicked" &&
             changes[1].revision == 10);
    for (const auto& change : changes) {
        VF_CHECK(replica.apply_change(change) == ErrorCode::SUCCESS);
    }
    VF_CHECK(replica.revision() == 10);

    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
