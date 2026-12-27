// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/observation_transport.hpp>
#include <view_ferry/shared_control.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    struct Meter final : SharedControl {
        using SharedControl::set_field;

        std::atomic<bool> update_during_draw{false};

        bool wait_for_reentrant_draw() {
            std::unique_lock<std::mutex> lock(mutex_);
            return painted_.wait_for(lock, std::chrono::seconds(5), [this] {
                return done_;
            }) && stable_;
        }

    private:
        const char* on_observation_type() const noexcept override {
            return "meter";
        }

        void on_draw_shared(const ControlDrawEvent&,
                            const SharedFields& snapshot) noexcept override {
            if (!update_during_draw.exchange(false)) {
                return;
            }
            const auto before = snapshot.find("peak");
            SharedFields read;
            const bool stable =
                before != snapshot.end() && before->second == "worker" &&
                set_field(peak_, drawn_value_) == OK && fields(read) == OK &&
                read.find("peak") != read.end() &&
                read.find("peak")->second == "drawn" &&
                before->second == "worker";
            {
                std::lock_guard<std::mutex> lock(mutex_);
                stable_ = stable;
                done_ = true;
            }
            painted_.notify_one();
        }

        const std::string peak_ = "peak";
        const std::string drawn_value_ = "drawn";
        std::mutex mutex_;
        std::condition_variable painted_;
        bool stable_ = false;
        bool done_ = false;
    };

    const std::string* property(const ObservationControl& control,
                                const char* name) noexcept {
        for (const auto& entry : control.properties) {
            if (entry.name == name) {
                return &entry.value;
            }
        }
        return nullptr;
    }
}  // namespace

int main() {
    using namespace view_ferry;
    Meter meter;
    MainWindows window;
    const std::string wide_key(63, 'k');
    const auto wide_property = SHARED_FIELD_PREFIX + wide_key;
    VF_CHECK(meter.set_size({128, 48}) == OK &&
             meter.set_field("peak", "ready") == OK &&
             meter.set_field("empty", "") == OK &&
             meter.set_field("secret", "local policy") == OK &&
             meter.set_field(wide_key, "wide name") == OK &&
             window.construct() == OK && window.attach(meter) == OK);

    ObservationSnapshot snapshot;
    VF_CHECK(window.observation_snapshot(snapshot) == OK &&
             snapshot.controls.size() == 1);
    const auto identity = snapshot.controls[0].identity;
    const auto revision = snapshot.revision;
    const auto* initial = property(snapshot.controls[0], "data.peak");
    const auto* empty = property(snapshot.controls[0], "data.empty");
    const auto* wide = property(snapshot.controls[0], wide_property.c_str());
    VF_CHECK(snapshot.controls[0].type == "meter" && initial &&
             *initial == "ready" && empty && empty->empty() && wide &&
             *wide == "wide name");

    ErrorCode first = ErrorCode::INVALID_STATE;
    ErrorCode duplicate = ErrorCode::INVALID_STATE;
    std::thread worker([&] { first = meter.set_field("peak", "worker"); });
    std::thread same_update(
        [&] { duplicate = meter.set_field("peak", "worker"); });
    worker.join();
    same_update.join();
    VF_CHECK(first == OK && duplicate == OK);
    std::vector<ObservationChange> changes;
    VF_CHECK(window.observation_changes(revision, changes) == OK &&
             changes.size() == 1 &&
             changes[0].kind == ObservationChangeKind::PROPERTY &&
             changes[0].identity == identity &&
             changes[0].property_name == "data.peak" &&
             changes[0].property_value == "worker");

    ObservationSessionAccessPolicy policy;
    policy.sharing_enabled = true;
    policy.visible_controls.push_back(identity);
    policy.hidden_properties.push_back("data.secret");
    ObservationTransportBatch batch;
    ObservationSessionDecisionResult decision;
    VF_CHECK(window.observation_prepare({}, policy, batch, decision) == OK &&
             decision.decision == ObservationSessionDecision::SNAPSHOT &&
             batch.frames.size() == 1);
    ObservationSnapshot filtered;
    const auto& frame = batch.frames.front();
    VF_CHECK(observation_wire_decode_snapshot(frame.data(), frame.size(),
                                              filtered) == OK &&
             filtered.controls.size() == 1 &&
             property(filtered.controls[0], "data.peak") &&
             !property(filtered.controls[0], "data.secret"));

    meter.update_during_draw = true;
    VF_CHECK(window.show() == OK && meter.invalidate() == OK &&
             meter.wait_for_reentrant_draw());

    VF_CHECK(window.detach(meter) == OK &&
             meter.set_field("peak", "detached") == OK &&
             window.attach(meter) == OK &&
             window.observation_snapshot(snapshot) == OK &&
             snapshot.controls.size() == 1 &&
             snapshot.controls[0].identity != identity);
    const auto* reattached = property(snapshot.controls[0], "data.peak");
    VF_CHECK(reattached && *reattached == "detached");
    VF_CHECK(window.destruct() == OK);
    return 0;
}
