// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <string>
#include <vector>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/observation_transport.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    struct TestControl final : view_ferry::Control {};
}  // namespace

int main() {
    using view_ferry::Control;
    using view_ferry::ErrorCode;
    using view_ferry::LayoutConstraints;
    using view_ferry::MainWindows;
    using view_ferry::MainWindowsState;
    using view_ferry::ObservationChange;
    using view_ferry::ObservationRevision;
    using view_ferry::ObservationSnapshot;

    MainWindows window;
    TestControl control;
    LayoutConstraints constraints;
    bool visible = true;
    bool attached = true;
    int x = 10;
    int y = 20;
    unsigned int width = 30;
    unsigned int height = 40;
    std::string title("unchanged");
    ObservationSnapshot snapshot;
    ObservationRevision cursor = 7;
    std::vector<ObservationChange> changes;
    view_ferry::ObservationPage page;
    page.next = {8, 7};
    page.through = 9;
    page.changes.resize(1);
    page.changes.front().window = 8;
    view_ferry::ObservationTransportBatch batch;
    view_ferry::ObservationSessionDecisionResult decision;
    decision.revision = cursor;

    VF_CHECK(window.state() == MainWindowsState::EMPTY);
    VF_CHECK(window.construct() == ErrorCode::WINDOW_CREATION_FAILED);
    VF_CHECK(window.state() == MainWindowsState::EMPTY);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(control) == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.attach(control, control) == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.detach(control) == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.set_layout(control, constraints) == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.clear_layout(control) == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.relayout() == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.show() == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.show_inactive() == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.hide() == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.is_visible(visible) == ErrorCode::NOT_CONSTRUCTED &&
             visible);
    VF_CHECK(window.set_title("unsupported") == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.title(title) == ErrorCode::NOT_CONSTRUCTED &&
             title == "unchanged");
    VF_CHECK(window.set_position(1, 2) == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.position(x, y) == ErrorCode::NOT_CONSTRUCTED && x == 10 &&
             y == 20);
    VF_CHECK(window.set_size(100, 200) == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.size(width, height) == ErrorCode::NOT_CONSTRUCTED &&
             width == 30 && height == 40);
    VF_CHECK(window.close() == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.wait_closed() == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.join() == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.observation_subscribe(snapshot, cursor) ==
             ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.observation_changes(0, changes) == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.observation_page(page.next, 2, page) ==
                 ErrorCode::NOT_CONSTRUCTED &&
             page.next.window == 8 && page.next.revision == 7 &&
             page.through == 9 && page.changes.size() == 1 &&
             page.changes.front().window == 8);
    VF_CHECK(window.state() == MainWindowsState::EMPTY);
    VF_CHECK(window.observation_prepare({}, {}, batch, decision) ==
                 ErrorCode::NOT_CONSTRUCTED &&
             decision.revision == cursor);
    view_ferry::ObservationTransportPage transport_page;
    transport_page.through = 91;
    transport_page.decision.revision = cursor;
    transport_page.batch.frames = {{5, 2}};
    VF_CHECK(window.observation_prepare_page({}, {}, transport_page) ==
                 ErrorCode::NOT_CONSTRUCTED &&
             transport_page.through == 91 &&
             transport_page.decision.revision == cursor &&
             transport_page.batch.frames.size() == 1 &&
             transport_page.batch.frames.front().size() == 2 &&
             transport_page.batch.frames.front().front() == 5);
    view_ferry::InteractionResult response;
    response.sequence = 19;
    VF_CHECK(window.interact({}, {}, response) == ErrorCode::NOT_CONSTRUCTED &&
             response.sequence == 19);
    VF_CHECK(control.is_attached(attached) == ErrorCode::SUCCESS && !attached);
    return 0;
}
