// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <string>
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

    const int worker_count = 4;
    const int updates_per_worker = 64;
    std::atomic<int> failures(0);
    std::vector<std::thread> workers;
    for (int worker = 0; worker < worker_count; ++worker) {
        workers.emplace_back([&host, &failures, control, worker,
                              updates_per_worker]() {
            for (int update = 0; update < updates_per_worker; ++update) {
                ObservationChange local_change;
                const std::string name =
                    "worker_" + std::to_string(worker) + "_" +
                    std::to_string(update);
                if (host.set_property(control, name, "value", local_change) !=
                    ErrorCode::SUCCESS) {
                    ++failures;
                }
            }
        });
    }

    std::thread reader([&host, &failures]() {
        for (int sample = 0; sample < 64; ++sample) {
            ObservationSnapshot snapshot;
            std::vector<ObservationChange> changes;
            if (host.snapshot(snapshot) != ErrorCode::SUCCESS ||
                host.changes_since(0, changes) != ErrorCode::SUCCESS ||
                changes.empty() ||
                changes.back().revision !=
                    static_cast<ObservationRevision>(changes.size())) {
                ++failures;
            }
        }
    });

    for (auto& worker : workers) {
        worker.join();
    }
    reader.join();

    ObservationSnapshot snapshot;
    std::vector<ObservationChange> changes;
    const auto expected_updates = worker_count * updates_per_worker;
    VF_CHECK(failures.load() == 0);
    VF_CHECK(host.snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == static_cast<ObservationRevision>(
                                      expected_updates + 1) &&
             snapshot.controls.size() == 1 &&
             snapshot.controls[0].properties.size() ==
                 static_cast<std::size_t>(expected_updates));
    VF_CHECK(host.changes_since(0, changes) == ErrorCode::SUCCESS &&
             changes.size() == static_cast<std::size_t>(expected_updates + 1));
    return 0;
}
