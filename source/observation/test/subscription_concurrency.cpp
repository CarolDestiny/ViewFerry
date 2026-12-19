// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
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
    ObservationIdentity panel = OBSERVATION_ROOT;
    ObservationIdentity button = OBSERVATION_ROOT;
    ObservationChange change;
    VF_CHECK(host.attach(OBSERVATION_ROOT, "panel", panel, change) ==
             ErrorCode::SUCCESS);
    VF_CHECK(host.attach(panel, "button", button, change) ==
             ErrorCode::SUCCESS);

    ObservationSessionAccessPolicy policy;
    policy.sharing_enabled = true;
    policy.visible_controls.push_back(button);
    std::atomic<int> failures(0);
    const int update_count = 128;
    std::thread writer([&host, &failures, button, update_count]() {
        for (int index = 0; index < update_count; ++index) {
            ObservationChange local_change;
            const auto name = std::string("field_") + std::to_string(index);
            if (host.set_property(button, name, "value", local_change) !=
                ErrorCode::SUCCESS) {
                ++failures;
            }
        }
    });
    std::thread subscriber([&host, &policy, &failures]() {
        for (int sample = 0; sample < 256; ++sample) {
            ObservationSnapshot snapshot;
            ObservationRevision cursor = 999;
            if (observation_session_subscribe(host, policy, snapshot, cursor) !=
                    ErrorCode::SUCCESS ||
                snapshot.revision != cursor || snapshot.controls.size() != 2 ||
                snapshot.controls[0].parent != OBSERVATION_ROOT ||
                snapshot.controls[1].parent != snapshot.controls[0].identity) {
                ++failures;
            }
        }
    });
    writer.join();
    subscriber.join();

    ObservationSnapshot final_snapshot;
    ObservationRevision final_cursor = 0;
    VF_CHECK(failures.load() == 0 &&
             observation_session_subscribe(host, policy, final_snapshot,
                                           final_cursor) == ErrorCode::SUCCESS &&
             final_snapshot.revision == final_cursor &&
             final_snapshot.controls.size() == 2 &&
             final_snapshot.controls[1].properties.size() ==
                 static_cast<std::size_t>(update_count));
    return 0;
}
