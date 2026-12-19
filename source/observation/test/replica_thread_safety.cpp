// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>
#include <view_ferry/observation.hpp>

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
    ObservationIdentity control = OBSERVATION_ROOT;
    ObservationChange change;
    VF_CHECK(host.attach(OBSERVATION_ROOT, "panel", control, change) ==
             ErrorCode::SUCCESS);

    ObservationSnapshot baseline;
    VF_CHECK(host.snapshot(baseline) == ErrorCode::SUCCESS);
    std::vector<ObservationChange> updates;
    const int update_count = 128;
    for (int index = 0; index < update_count; ++index) {
        const auto name = std::string("field_") + std::to_string(index);
        VF_CHECK(host.set_property(control, name, "value", change) ==
                 ErrorCode::SUCCESS);
        updates.push_back(change);
    }

    ObservationReplica replica;
    VF_CHECK(replica.apply_snapshot(baseline) == ErrorCode::SUCCESS);
    std::atomic<int> failures(0);
    std::thread writer([&replica, &updates, &failures]() {
        for (const auto& update : updates) {
            if (replica.apply_change(update) != ErrorCode::SUCCESS) {
                ++failures;
            }
        }
    });
    std::thread reader([&replica, &failures]() {
        ObservationRevision previous = replica.revision();
        for (int sample = 0; sample < 256; ++sample) {
            ObservationSnapshot snapshot;
            if (replica.snapshot(snapshot) != ErrorCode::SUCCESS ||
                snapshot.revision < previous) {
                ++failures;
            }
            previous = snapshot.revision;
        }
    });
    writer.join();
    reader.join();

    ObservationSnapshot result;
    VF_CHECK(failures.load() == 0 &&
             replica.snapshot(result) == ErrorCode::SUCCESS &&
             result.revision ==
                 baseline.revision + static_cast<ObservationRevision>(
                                         update_count) &&
             result.controls.size() == 1 &&
             result.controls[0].properties.size() ==
                 static_cast<std::size_t>(update_count));
    return 0;
}
