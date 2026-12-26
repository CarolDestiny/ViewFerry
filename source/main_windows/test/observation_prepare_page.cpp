// SPDX-License-Identifier: Apache-2.0

#include <cstddef>
#include <cstdio>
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
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto SNAPSHOT = ObservationSessionDecision::SNAPSHOT;
    constexpr auto CHANGES = ObservationSessionDecision::CHANGES;
    constexpr auto FRAME_LIMIT = OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES;
    constexpr auto UPDATE_COUNT = static_cast<int>(FRAME_LIMIT / 2) + 8;

    class Probe final : public Control {};

    bool filtered_snapshot(const ObservationTransportPage& page,
                           ObservationSnapshot& snapshot) {
        if (page.decision.decision != SNAPSHOT ||
            page.batch.decision != SNAPSHOT || page.batch.frames.size() != 1 ||
            page.has_more() || page.through != page.decision.revision) {
            return false;
        }
        const auto& frame = page.batch.frames.front();
        if (observation_wire_decode_snapshot(frame.data(), frame.size(),
                                             snapshot) != OK ||
            snapshot.window != page.decision.window ||
            snapshot.revision != page.through ||
            snapshot.controls.size() != 1) {
            return false;
        }
        for (const auto& property : snapshot.controls[0].properties) {
            if (property.name == "enabled") {
                return false;
            }
        }
        return true;
    }

    bool apply_changes(const ObservationTransportPage& page, std::size_t count,
                       const ObservationSessionHello& hello,
                       ObservationReplica& replica) {
        if (page.decision.decision != CHANGES ||
            page.batch.decision != CHANGES ||
            page.decision.window != hello.last_window ||
            page.batch.window != hello.last_window ||
            page.batch.frames.size() != count ||
            page.decision.revision != hello.last_revision + count) {
            return false;
        }
        ObservationTransportBatchValidationResult validation;
        if (observation_transport_validate_batch(page.batch, validation) !=
                OK ||
            !validation.accepted) {
            return false;
        }
        auto previous = hello.last_revision;
        for (const auto& frame : page.batch.frames) {
            ObservationChange change;
            if (observation_wire_decode_change(frame.data(), frame.size(),
                                               change) != OK ||
                change.window != hello.last_window ||
                change.revision != ++previous ||
                replica.apply_change(change) != OK) {
                return false;
            }
        }
        return true;
    }
}  // namespace

int main() {
    Probe control;
    MainWindows window;
    ObservationSessionAccessPolicy policy;
    policy.sharing_enabled = true;
    policy.hidden_properties.push_back("enabled");
    ObservationTransportPage page;
    page.through = 42;
    VF_CHECK(window.observation_prepare_page({}, policy, page) ==
                 ErrorCode::NOT_CONSTRUCTED &&
             page.through == 42);
    VF_CHECK(window.construct() == OK && window.attach(control) == OK);

    VF_CHECK(window.observation_prepare_page({}, policy, page) == OK);
    ObservationSnapshot snapshot;
    ObservationReplica replica;
    VF_CHECK(filtered_snapshot(page, snapshot) &&
             replica.apply_snapshot(snapshot) == OK);
    const auto baseline = snapshot.revision;
    ObservationSessionHello hello;
    hello.last_window = snapshot.window;
    hello.last_revision = baseline;

    for (int i = 1; i <= UPDATE_COUNT; ++i) {
        VF_CHECK(control.set_position({i, i}) == OK);
    }
    const auto through = baseline + 2 * UPDATE_COUNT;
    VF_CHECK(window.observation_prepare_page(hello, policy, page) == OK);
    VF_CHECK(page.through == through && page.has_more() &&
             apply_changes(page, FRAME_LIMIT, hello, replica));
    hello.last_revision = page.decision.revision;

    // The same result object can be reused. Changes after the fixed end
    // stay out of this continuation even though the host has advanced.
    VF_CHECK(control.set_position({UPDATE_COUNT + 1, UPDATE_COUNT + 1}) == OK);
    VF_CHECK(window.observation_prepare_page(hello, policy, page,
                                             page.through) == OK);
    VF_CHECK(
        page.through == through && !page.has_more() &&
        apply_changes(page, 2 * UPDATE_COUNT - FRAME_LIMIT, hello, replica));
    hello.last_revision = page.decision.revision;
    VF_CHECK(hello.last_revision == through);

    VF_CHECK(window.observation_prepare_page(hello, policy, page) == OK);
    VF_CHECK(page.through == through + 2 && !page.has_more() &&
             apply_changes(page, 2, hello, replica));
    hello.last_revision = page.decision.revision;

    const auto frames = page.batch.frames;
    const auto through_before_failure = page.through;
    for (const auto invalid_through :
         {hello.last_revision - 1, hello.last_revision + 1}) {
        VF_CHECK(window.observation_prepare_page(hello, policy, page,
                                                 invalid_through) ==
                 ErrorCode::INVALID_ARGUMENT);
        VF_CHECK(page.through == through_before_failure &&
                 page.decision.revision == hello.last_revision &&
                 page.decision.window == hello.last_window &&
                 page.decision.decision == CHANGES &&
                 page.batch.decision == CHANGES && page.batch.frames == frames);
    }

    // A hidden change inside the requested interval requires a fresh
    // snapshot. Its end includes the later visible updates.
    VF_CHECK(control.disable() == OK);
    VF_CHECK(control.set_position({UPDATE_COUNT + 2, UPDATE_COUNT + 2}) == OK);
    VF_CHECK(window.observation_prepare_page(hello, policy, page,
                                             hello.last_revision + 1) == OK);
    VF_CHECK(filtered_snapshot(page, snapshot) &&
             snapshot.revision == hello.last_revision + 3 &&
             replica.apply_snapshot(snapshot) == OK);
    hello.last_revision = page.decision.revision;

    VF_CHECK(window.close() == OK && window.wait_closed() == OK);
    VF_CHECK(window.observation_prepare_page(hello, policy, page) == OK);
    VF_CHECK(page.through == hello.last_revision + 1 && !page.has_more() &&
             apply_changes(page, 1, hello, replica));
    VF_CHECK(replica.snapshot(snapshot) == OK && snapshot.controls.empty());
    VF_CHECK(window.destruct() == OK);
    VF_CHECK(window.observation_prepare_page(hello, policy, page) ==
                 ErrorCode::NOT_CONSTRUCTED &&
             page.through == hello.last_revision + 1);
    return 0;
}
