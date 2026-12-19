// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>
#include <view_ferry/observation_session.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;
    ObservationHost host;
    ObservationIdentity button = OBSERVATION_ROOT;
    ObservationChange setup_change;
    VF_CHECK(host.attach(OBSERVATION_ROOT, "button", button, setup_change) ==
             ErrorCode::SUCCESS);

    ObservationSnapshot baseline;
    VF_CHECK(host.snapshot(baseline) == ErrorCode::SUCCESS);
    ObservationSessionAccessPolicy policy;
    policy.sharing_enabled = true;
    policy.visible_controls.push_back(button);

    ObservationSessionActionRequest request;
    request.role = ObservationSessionClientRole::CONTROLLER;
    request.window = baseline.window;
    request.expected_revision = baseline.revision;
    request.identity = button;
    request.action = "click";

    std::atomic<int> failures(0);
    std::atomic<int> accepted(0);
    std::atomic<int> stale(0);
    auto run_request = [&]() {
        ObservationSessionActionDecision decision;
        ObservationChange change;
        change.revision = 999;
        change.action = "unchanged";
        const auto result = observation_session_execute_action(
            host, request, policy, decision, change);
        if (result != ErrorCode::SUCCESS) {
            ++failures;
        }
        if (decision.accepted) {
            ++accepted;
            if (change.kind != ObservationChangeKind::ACTION ||
                change.action != "click") {
                ++failures;
            }
        } else if (decision.rejection ==
                   ObservationSessionActionRejection::STALE_STATE) {
            ++stale;
            if (change.revision != 999 || change.action != "unchanged") {
                ++failures;
            }
        } else {
            ++failures;
        }
    };

    std::vector<std::thread> workers;
    for (unsigned index = 0; index != 32; ++index) {
        workers.emplace_back(run_request);
    }
    for (auto& worker : workers) {
        worker.join();
    }

    std::vector<ObservationChange> changes;
    VF_CHECK(failures.load() == 0 && accepted.load() == 1 && stale.load() == 31);
    VF_CHECK(host.revision() == baseline.revision + 1 &&
             host.changes_since(baseline.revision, changes) ==
                 ErrorCode::SUCCESS &&
             changes.size() == 1 &&
             changes[0].kind == ObservationChangeKind::ACTION &&
             changes[0].action == "click");
    return 0;
}
