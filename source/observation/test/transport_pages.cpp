// SPDX-License-Identifier: Apache-2.0

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <view_ferry/observation_read_only.hpp>

#define CHECK(expression)                                                 \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return false;                                                 \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using Kind = ObservationReadOnlyKind;
    using Message = ObservationReadOnlyMessage;
    using Decision = ObservationSessionDecision;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto INVALID = ErrorCode::INVALID_ARGUMENT;
    constexpr auto MAX_FRAMES = OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES;

    const std::string* property(const ObservationSnapshot& state,
                                ObservationIdentity identity,
                                const char* name) noexcept {
        for (const auto& control : state.controls) {
            if (control.identity == identity) {
                for (const auto& field : control.properties) {
                    if (field.name == name) {
                        return &field.value;
                    }
                }
            }
        }
        return nullptr;
    }

    bool has_value(const ObservationSnapshot& state,
                   ObservationIdentity identity, const char* name,
                   const std::string& expected) noexcept {
        const auto* value = property(state, identity, name);
        return value && *value == expected;
    }

    ObservationSessionHello resume(const ObservationSnapshot& state) noexcept {
        ObservationSessionHello hello;
        hello.last_window = state.window;
        hello.last_revision = state.revision;
        return hello;
    }

    bool apply(const ObservationTransportPage& page, ObservationSnapshot& state,
               std::uint64_t session = 1, Message* confirmation = nullptr) {
        ObservationTransportBatchSummary summary;
        CHECK(observation_transport_summarize_batch(page.batch, summary) == OK);
        CHECK(summary.within_limits);

        Message offer;
        std::vector<std::uint8_t> wire;
        CHECK(observation_read_only_offer(session, page.decision, offer) == OK);
        CHECK(observation_read_only_encode(offer, wire) == OK);
        CHECK(observation_read_only_decode(wire, offer) == OK);
        CHECK(observation_read_only_apply(offer, page.batch, state) == OK);
        CHECK(state.window == offer.window && state.revision == offer.revision);
        if (confirmation) {
            offer.kind = Kind::APPLIED;
            *confirmation = offer;
        }
        return true;
    }

    bool handshake(const ObservationSnapshot& viewer, std::uint64_t session,
                   const Message& confirmation,
                   ObservationSessionHello& result) {
        Message hello;
        hello.session = session;
        hello.window = viewer.window;
        hello.revision = viewer.revision;
        std::vector<std::uint8_t> wire;
        CHECK(observation_read_only_encode(hello, wire) == OK);
        CHECK(observation_read_only_decode(wire, hello) == OK);
        CHECK(observation_read_only_request(hello, confirmation, result) == OK);
        return true;
    }

    bool same_page(const ObservationTransportPage& a,
                   const ObservationTransportPage& b) {
        return a.through == b.through &&
               a.decision.decision == b.decision.decision &&
               a.decision.rejection == b.decision.rejection &&
               a.decision.window == b.decision.window &&
               a.decision.revision == b.decision.revision &&
               a.batch.decision == b.batch.decision &&
               a.batch.rejection == b.batch.rejection &&
               a.batch.window == b.batch.window &&
               a.batch.frames == b.batch.frames;
    }

    bool frame_limit_and_reconnect() {
        ObservationHost host;
        ObservationTransportPublisher publisher(host);
        ObservationSessionAccessPolicy policy;
        policy.sharing_enabled = true;
        ObservationIdentity label = 0;
        ObservationChange change;
        const std::string field = "value";
        CHECK(host.attach(OBSERVATION_ROOT, "label", label, change) == OK);

        ObservationTransportPage page;
        ObservationSnapshot viewer;
        viewer.window = OBSERVATION_ROOT;
        CHECK(publisher.prepare_page({}, policy, page) == OK);
        CHECK(page.decision.decision == Decision::SNAPSHOT &&
              page.through == change.revision && !page.has_more());
        CHECK(apply(page, viewer));

        const auto baseline = viewer.revision;
        for (std::size_t i = 0; i <= MAX_FRAMES; ++i) {
            CHECK(host.set_property(label, field, std::to_string(i), change) ==
                  OK);
        }
        const auto horizon = change.revision;
        CHECK(horizon == baseline + MAX_FRAMES + 1);
        ObservationTransportBatch old_batch;
        ObservationSessionDecisionResult old_decision;
        CHECK(publisher.prepare(resume(viewer), policy, old_batch,
                                old_decision) == INVALID);

        CHECK(publisher.prepare_page(resume(viewer), policy, page) == OK);
        CHECK(page.decision.decision == Decision::CHANGES && page.has_more() &&
              page.through == horizon &&
              page.batch.frames.size() == MAX_FRAMES &&
              page.decision.revision == baseline + MAX_FRAMES);
        Message confirmation;
        CHECK(apply(page, viewer, 1, &confirmation));
        CHECK(has_value(viewer, label, field.c_str(),
                        std::to_string(MAX_FRAMES - 1)));

        CHECK(host.set_property(label, field, "after horizon", change) == OK);
        CHECK(publisher.prepare_page(resume(viewer), policy, page, horizon) ==
              OK);
        CHECK(page.decision.decision == Decision::CHANGES &&
              page.through == horizon && !page.has_more() &&
              page.batch.frames.size() == 1 &&
              page.decision.revision == horizon);

        auto truncated = page.batch;
        truncated.frames.clear();
        Message offer;
        CHECK(observation_read_only_offer(1, page.decision, offer) == OK);
        CHECK(observation_read_only_apply(offer, truncated, viewer) ==
                  ErrorCode::INVALID_STATE &&
              viewer.revision == confirmation.revision);

        // A break during delivery leaves the previous complete page as the
        // confirmed cursor. Reconnect and replay the pending page.
        ObservationSessionHello hello;
        CHECK(handshake(viewer, 1, confirmation, hello));
        CHECK(hello.last_window == viewer.window &&
              hello.last_revision == confirmation.revision);
        ObservationTransportPage replay;
        CHECK(publisher.prepare_page(hello, policy, replay, horizon) == OK);
        CHECK(same_page(page, replay));
        CHECK(apply(replay, viewer, 2, &confirmation));
        CHECK(has_value(viewer, label, field.c_str(),
                        std::to_string(MAX_FRAMES)));
        CHECK(publisher.prepare_page(resume(viewer), policy, page, horizon) ==
              OK);
        CHECK(page.decision.decision == Decision::CHANGES &&
              page.through == horizon && page.decision.revision == horizon &&
              page.batch.frames.empty() && !page.has_more());

        // Apply the next page on the same session without confirming it.
        CHECK(publisher.prepare_page(resume(viewer), policy, page) == OK);
        CHECK(page.decision.decision == Decision::CHANGES &&
              page.batch.frames.size() == 1 &&
              page.decision.revision == horizon + 1);
        CHECK(apply(page, viewer, 2));
        CHECK(viewer.revision == confirmation.revision + 1);
        CHECK(handshake(viewer, 2, confirmation, hello));
        CHECK(hello.last_window == OBSERVATION_ROOT &&
              hello.last_revision == 0);
        CHECK(publisher.prepare_page(hello, policy, page) == OK);
        CHECK(page.decision.decision == Decision::SNAPSHOT &&
              page.through == horizon + 1 && !page.has_more());
        CHECK(apply(page, viewer, 3));
        CHECK(has_value(viewer, label, field.c_str(), "after horizon"));
        return true;
    }

    bool filtered_changes_and_structure() {
        ObservationHost host;
        ObservationTransportPublisher publisher(host);
        ObservationIdentity panel = 0, shared = 0, local = 0, extra = 0;
        ObservationChange change;
        CHECK(host.attach(OBSERVATION_ROOT, "panel", panel, change) == OK);
        CHECK(host.attach(panel, "label", shared, change) == OK);
        CHECK(host.attach(panel, "label", local, change) == OK);
        CHECK(host.set_property(local, "text", "host only", change) == OK);

        ObservationSessionAccessPolicy policy;
        policy.sharing_enabled = true;
        policy.visible_controls = {shared};
        policy.hidden_properties = {"private"};
        ObservationTransportPage page;
        ObservationSnapshot viewer;
        viewer.window = OBSERVATION_ROOT;
        CHECK(publisher.prepare_page({}, policy, page) == OK);
        CHECK(apply(page, viewer));
        CHECK(viewer.controls.size() == 2 &&
              viewer.controls[0].identity == panel &&
              viewer.controls[1].identity == shared &&
              viewer.controls[1].parent == panel);

        // A selected control and its required ancestor both remain visible.
        CHECK(host.set_property(panel, "text", "ancestor", change) == OK);
        const auto visible_through = change.revision;
        CHECK(host.set_property(shared, "private", "secret", change) == OK);
        const auto hidden_through = change.revision;
        CHECK(host.set_property(shared, "text", "visible", change) == OK);
        CHECK(publisher.prepare_page(resume(viewer), policy, page,
                                     visible_through) == OK);
        CHECK(page.decision.decision == Decision::CHANGES &&
              page.batch.frames.size() == 1 && !page.has_more());
        CHECK(apply(page, viewer));
        CHECK(has_value(viewer, panel, "text", "ancestor"));

        CHECK(publisher.prepare_page(resume(viewer), policy, page,
                                     hidden_through) == OK);
        CHECK(page.decision.decision == Decision::SNAPSHOT &&
              page.through == change.revision && !page.has_more());
        CHECK(apply(page, viewer));
        CHECK(has_value(viewer, shared, "text", "visible") &&
              !property(viewer, shared, "private") &&
              !property(viewer, local, "text"));

        CHECK(host.set_property(local, "text", "different secret", change) ==
              OK);
        CHECK(publisher.prepare_page(resume(viewer), policy, page) == OK);
        CHECK(page.decision.decision == Decision::SNAPSHOT &&
              page.through == change.revision);
        CHECK(apply(page, viewer));
        CHECK(viewer.controls.size() == 2 && !property(viewer, local, "text"));

        CHECK(host.attach(panel, "label", extra, change) == OK);
        CHECK(publisher.prepare_page(resume(viewer), policy, page) == OK);
        CHECK(page.decision.decision == Decision::SNAPSHOT &&
              page.through == change.revision);
        CHECK(apply(page, viewer));
        CHECK(viewer.controls.size() == 2);
        CHECK(host.detach(extra, change) == OK);
        CHECK(publisher.prepare_page(resume(viewer), policy, page) == OK);
        CHECK(page.decision.decision == Decision::SNAPSHOT &&
              page.through == change.revision);
        CHECK(apply(page, viewer));
        CHECK(viewer.controls.size() == 2);

        const auto previous = page;
        CHECK(host.detach(shared, change) == OK);
        CHECK(publisher.prepare_page(resume(viewer), policy, page) == INVALID);
        CHECK(same_page(page, previous));
        return true;
    }

    bool hidden_after_first_page() {
        ObservationHost host;
        ObservationTransportPublisher publisher(host);
        ObservationIdentity label = 0;
        ObservationChange change;
        CHECK(host.attach(0, "label", label, change) == OK);
        ObservationSessionAccessPolicy policy;
        policy.sharing_enabled = true;
        policy.hidden_properties = {"note"};
        ObservationTransportPage page;
        ObservationSnapshot viewer;
        viewer.window = OBSERVATION_ROOT;
        CHECK(publisher.prepare_page({}, policy, page) == OK);
        CHECK(apply(page, viewer));

        const auto last = resume(viewer);
        CHECK(publisher.prepare_page(last, policy, page,
                                     last.last_revision + 1) == INVALID);
        for (std::size_t i = 0; i < MAX_FRAMES; ++i) {
            CHECK(host.set_property(label, "text", std::to_string(i), change) ==
                  OK);
        }
        CHECK(host.set_property(label, "note", "private", change) == OK);
        const auto end = change.revision;
        ObservationTransportBatch whole;
        ObservationSessionDecisionResult decision;
        CHECK(publisher.prepare(last, policy, whole, decision) == OK &&
              decision.decision == Decision::SNAPSHOT &&
              decision.revision == end);

        CHECK(publisher.prepare_page(last, policy, page) == OK &&
              page.has_more() && page.decision.revision == end - 1);
        CHECK(apply(page, viewer));
        const auto previous = page;
        CHECK(publisher.prepare_page(resume(viewer), policy, page, end - 2) ==
                  INVALID &&
              same_page(previous, page));
        CHECK(publisher.prepare_page(resume(viewer), policy, page, end) == OK &&
              page.decision.decision == Decision::SNAPSHOT &&
              !page.has_more() && page.decision.revision == end);
        CHECK(apply(page, viewer) && !property(viewer, label, "note"));

        auto wrong = resume(viewer);
        ++wrong.last_revision;
        CHECK(publisher.prepare_page(wrong, policy, page) == OK &&
              page.decision.decision == Decision::REJECTED &&
              page.batch.frames.empty() && !page.has_more() &&
              page.decision.rejection ==
                  ObservationSessionRejection::INVALID_REVISION);
        return true;
    }

    bool shared_tree_changes() {
        ObservationHost host;
        ObservationTransportPublisher publisher(host);
        ObservationSessionAccessPolicy policy;
        policy.sharing_enabled = true;
        ObservationTransportPage page;
        ObservationSnapshot viewer;
        viewer.window = OBSERVATION_ROOT;
        ObservationIdentity panel = 0, child = 0;
        ObservationChange change;

        CHECK(host.attach(OBSERVATION_ROOT, "panel", panel, change) == OK);
        CHECK(publisher.prepare_page({}, policy, page) == OK);
        CHECK(apply(page, viewer));
        CHECK(host.attach(panel, "label", child, change) == OK);
        CHECK(host.set_property(child, "text", "attached", change) == OK);
        CHECK(host.record_action(child, "activate", change) == OK);
        const auto through = change.revision;
        CHECK(host.detach(panel, change) == OK);
        CHECK(publisher.prepare_page(resume(viewer), policy, page, through) ==
              OK);
        CHECK(page.decision.decision == Decision::CHANGES &&
              page.batch.frames.size() == 3 && !page.has_more());
        CHECK(apply(page, viewer));
        CHECK(viewer.controls.size() == 2 &&
              viewer.controls[1].parent == panel &&
              has_value(viewer, child, "text", "attached"));
        CHECK(publisher.prepare_page(resume(viewer), policy, page) == OK);
        CHECK(page.decision.decision == Decision::CHANGES &&
              page.batch.frames.size() == 1 && !page.has_more());
        CHECK(apply(page, viewer));
        CHECK(viewer.controls.empty());
        return true;
    }

    // Run these cases explicitly so routine CTest runs stay small.
    bool oversized_change() {
        ObservationHost host;
        ObservationTransportPublisher publisher(host);
        ObservationSessionAccessPolicy policy;
        policy.sharing_enabled = true;
        ObservationTransportPage page;
        ObservationSnapshot viewer;
        viewer.window = OBSERVATION_ROOT;
        ObservationIdentity label = 0;
        ObservationChange change;

        CHECK(host.attach(OBSERVATION_ROOT, "label", label, change) == OK);
        CHECK(publisher.prepare_page({}, policy, page) == OK);
        CHECK(apply(page, viewer));
        const auto previous = page;

        auto hidden_policy = policy;
        hidden_policy.hidden_properties = {"text"};
        ObservationTransportPage hidden_page;
        ObservationSnapshot hidden_viewer;
        hidden_viewer.window = OBSERVATION_ROOT;
        CHECK(publisher.prepare_page({}, hidden_policy, hidden_page) == OK);
        CHECK(apply(hidden_page, hidden_viewer));

        const std::string too_large(OBSERVATION_WIRE_MAX_PAYLOAD, 'x');
        CHECK(host.set_property(label, "text", too_large, change) == OK);
        CHECK(publisher.prepare_page(resume(viewer), policy, page) == INVALID);
        CHECK(same_page(page, previous));
        CHECK(publisher.prepare_page(resume(hidden_viewer), hidden_policy,
                                     hidden_page) == OK);
        CHECK(hidden_page.decision.decision == Decision::SNAPSHOT &&
              hidden_page.decision.revision == change.revision &&
              !hidden_page.has_more());
        CHECK(apply(hidden_page, hidden_viewer));
        CHECK(!property(hidden_viewer, label, "text"));
        return true;
    }

    bool cumulative_byte_limit() {
        ObservationHost host;
        ObservationTransportPublisher publisher(host);
        ObservationSessionAccessPolicy policy;
        policy.sharing_enabled = true;
        ObservationTransportPage page;
        ObservationSnapshot viewer;
        viewer.window = OBSERVATION_ROOT;
        ObservationIdentity label = 0;
        ObservationChange change;
        CHECK(host.attach(OBSERVATION_ROOT, "label", label, change) == OK);
        CHECK(publisher.prepare_page({}, policy, page) == OK);
        CHECK(apply(page, viewer));
        const auto baseline = viewer.revision;
        {
            std::string value(13u * 1024u * 1024u, 'a');
            for (int i = 0; i < 5; ++i) {
                value[0] = static_cast<char>('a' + i);
                CHECK(host.set_property(label, "text", value, change) == OK);
            }
        }
        const auto horizon = change.revision;
        change = ObservationChange{};
        CHECK(publisher.prepare_page(resume(viewer), policy, page) == OK);
        CHECK(page.decision.decision == Decision::CHANGES &&
              page.through == horizon && page.has_more() &&
              page.batch.frames.size() == 4 &&
              page.decision.revision == baseline + 4);
        CHECK(apply(page, viewer));
        const auto* fourth = property(viewer, label, "text");
        CHECK(fourth && fourth->size() == 13u * 1024u * 1024u &&
              fourth->front() == 'd');

        page = ObservationTransportPage{};
        CHECK(publisher.prepare_page(resume(viewer), policy, page, horizon) ==
              OK);
        CHECK(page.decision.decision == Decision::CHANGES &&
              page.batch.frames.size() == 1 &&
              page.decision.revision == horizon && !page.has_more());
        CHECK(apply(page, viewer));
        const auto* fifth = property(viewer, label, "text");
        CHECK(fifth && fifth->size() == 13u * 1024u * 1024u &&
              fifth->front() == 'e');
        return true;
    }
}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--byte-limits") == 0) {
        return oversized_change() && cumulative_byte_limit() ? 0 : 1;
    }
    if (argc != 1) {
        return 2;
    }
    return frame_limit_and_reconnect() && filtered_changes_and_structure() &&
                   hidden_after_first_page() && shared_tree_changes()
               ? 0
               : 1;
}
