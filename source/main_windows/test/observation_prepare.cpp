// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <thread>
#include <view_ferry/button.hpp>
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
    class TestButton final : public view_ferry::Button {
    public:
        std::atomic<unsigned int> clicks{0};

    protected:
        void on_click(const view_ferry::ButtonClickEvent&) noexcept override {
            ++clicks;
        }
    };
}  // namespace

int main() {
    using namespace view_ferry;
    TestButton visible;
    TestButton private_button;
    MainWindows window;
    ObservationSessionAccessPolicy policy;
    policy.sharing_enabled = true;
    policy.hidden_properties.push_back("enabled");
    ObservationTransportBatch batch;
    ObservationSessionDecisionResult decision;
    VF_CHECK(window.observation_prepare({}, policy, batch, decision) ==
             ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(visible.set_text("pending") == ErrorCode::SUCCESS);
    VF_CHECK(private_button.set_text("private") == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(visible) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(private_button) == ErrorCode::SUCCESS);

    ObservationSnapshot source;
    VF_CHECK(window.observation_snapshot(source) == ErrorCode::SUCCESS &&
             source.controls.size() == 2);
    const auto selected = source.controls.front().identity;
    policy.visible_controls.push_back(selected);
    VF_CHECK(window.observation_prepare({}, policy, batch, decision) ==
                 ErrorCode::SUCCESS &&
             decision.decision == ObservationSessionDecision::SNAPSHOT &&
             decision.revision == source.revision && batch.frames.size() == 1);

    ObservationSnapshot initial;
    ObservationReplica replica;
    VF_CHECK(observation_wire_decode_snapshot(batch.frames[0].data(),
                                              batch.frames[0].size(),
                                              initial) == ErrorCode::SUCCESS &&
             initial.controls.size() == 1 &&
             initial.controls[0].identity == selected &&
             replica.apply_snapshot(initial) == ErrorCode::SUCCESS);

    ObservationSessionHello resume;
    resume.last_window = decision.window;
    resume.last_revision = decision.revision;
    ErrorCode update = ErrorCode::INVALID_STATE;
    ErrorCode prepared = ErrorCode::INVALID_STATE;
    std::thread worker([&] {
        update = visible.set_text("done");
        prepared = window.observation_prepare(resume, policy, batch, decision);
    });
    worker.join();
    VF_CHECK(update == ErrorCode::SUCCESS && prepared == ErrorCode::SUCCESS &&
             decision.decision == ObservationSessionDecision::CHANGES &&
             decision.revision == resume.last_revision + 1 &&
             batch.frames.size() == 1);
    ObservationChange change;
    VF_CHECK(
        observation_wire_decode_change(batch.frames[0].data(),
                                       batch.frames[0].size(),
                                       change) == ErrorCode::SUCCESS &&
        change.identity == selected && change.revision == decision.revision &&
        change.property_name == "text" && change.property_value == "done" &&
        replica.apply_change(change) == ErrorCode::SUCCESS);

    resume.last_revision = decision.revision;
    VF_CHECK(private_button.set_text("still private") == ErrorCode::SUCCESS);
    VF_CHECK(visible.disable() == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_prepare(resume, policy, batch, decision) ==
                 ErrorCode::SUCCESS &&
             decision.decision == ObservationSessionDecision::SNAPSHOT &&
             decision.revision == resume.last_revision + 2 &&
             batch.frames.size() == 1);
    ObservationSnapshot filtered;
    VF_CHECK(observation_wire_decode_snapshot(batch.frames[0].data(),
                                              batch.frames[0].size(),
                                              filtered) == ErrorCode::SUCCESS &&
             filtered.controls.size() == 1 &&
             filtered.controls[0].identity == selected &&
             filtered.revision == decision.revision);
    for (const auto& property : filtered.controls[0].properties) {
        VF_CHECK(property.name != "enabled");
    }
    VF_CHECK(replica.apply_snapshot(filtered) == ErrorCode::SUCCESS &&
             visible.clicks == 0 && private_button.clicks == 0);

    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
