// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>
#include <view_ferry/observation_transport.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::exit(1);                                                 \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using Kind = ObservationChangeKind;
    using Decision = ObservationSessionDecision;
    using Rejection = ObservationSessionRejection;
    constexpr auto OK = ErrorCode::SUCCESS;
    using Records = std::vector<ObservationChange>;

    bool same_change(const ObservationChange& a,
                     const ObservationChange& b) noexcept {
        return a.revision == b.revision && a.window == b.window &&
               a.kind == b.kind && a.identity == b.identity &&
               a.parent == b.parent && a.type == b.type &&
               a.property_name == b.property_name &&
               a.property_value == b.property_value && a.action == b.action;
    }

    bool same_snapshot(const ObservationSnapshot& a,
                       const ObservationSnapshot& b) noexcept {
        if (a.window != b.window || a.revision != b.revision ||
            a.controls.size() != b.controls.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a.controls.size(); ++i) {
            const auto& left = a.controls[i];
            const auto& right = b.controls[i];
            if (left.identity != right.identity ||
                left.parent != right.parent || left.type != right.type ||
                left.properties.size() != right.properties.size()) {
                return false;
            }
            for (std::size_t j = 0; j < left.properties.size(); ++j) {
                if (left.properties[j].name != right.properties[j].name ||
                    left.properties[j].value != right.properties[j].value) {
                    return false;
                }
            }
        }
        return true;
    }

    class Fixture {
    public:
        Fixture() {
            VF_CHECK(host.snapshot(initial) == OK);
            VF_CHECK(initial.window && initial.revision == 0 &&
                     initial.controls.empty());
        }

        ObservationIdentity add(ObservationIdentity parent,
                                const std::string& type) {
            ObservationIdentity id = 0;
            ObservationChange change;
            VF_CHECK(host.attach(parent, type, id, change) == OK);
            VF_CHECK(id != OBSERVATION_ROOT && change.identity == id &&
                     change.kind == Kind::ADD && change.parent == parent &&
                     change.type == type);
            remember(std::move(change));
            return id;
        }

        void remove(ObservationIdentity id) {
            ObservationChange change;
            VF_CHECK(host.detach(id, change) == OK);
            VF_CHECK(change.identity == id && change.kind == Kind::REMOVE);
            remember(std::move(change));
        }

        void property(ObservationIdentity id, const std::string& name,
                      const std::string& value) {
            ObservationChange change;
            VF_CHECK(host.set_property(id, name, value, change) == OK);
            VF_CHECK(change.identity == id && change.kind == Kind::PROPERTY &&
                     change.property_name == name &&
                     change.property_value == value);
            remember(std::move(change));
        }

        void action(ObservationIdentity id, const std::string& value) {
            ObservationChange change;
            VF_CHECK(host.record_action(id, value, change) == OK);
            VF_CHECK(change.identity == id && change.kind == Kind::ACTION &&
                     change.action == value);
            remember(std::move(change));
        }

        ObservationHost host;
        ObservationSnapshot initial;
        Records original;

    private:
        void remember(ObservationChange&& change) {
            VF_CHECK(change.window == initial.window &&
                     change.revision == original.size() + 1);
            original.push_back(std::move(change));
        }
    };

    void compare_records(const Fixture& fixture, const Records& actual,
                         std::size_t after, std::size_t end) {
        VF_CHECK(end >= after && end <= fixture.original.size() &&
                 actual.size() == end - after);
        for (std::size_t i = 0; i < actual.size(); ++i) {
            if (!same_change(actual[i], fixture.original[after + i])) {
                std::fprintf(stderr, "History differs at revision %zu\n",
                             after + i + 1);
                std::exit(1);
            }
        }
    }

    void verify_pages(const Fixture& fixture, std::size_t after,
                      std::size_t end, std::size_t limit) {
        ObservationPage page;
        page.next = {fixture.initial.window, after};
        do {
            const auto next = after + (std::min)(limit, end - after);
            VF_CHECK(fixture.host.read_page(page.next, limit, page, end) == OK);
            VF_CHECK(page.next.window == fixture.initial.window &&
                     page.next.revision == next && page.through == end &&
                     page.has_more() == (next < end));
            compare_records(fixture, page.changes, after, next);
            after = next;
        } while (after < end);
    }

    ObservationSnapshot verify_reads(const Fixture& fixture,
                                     ObservationIdentity root,
                                     ObservationIdentity survivor) {
        const auto end = fixture.original.size();
        ObservationReplica reference;
        VF_CHECK(reference.apply_snapshot(fixture.initial) == OK);

        std::size_t cursor = 0;
        const std::size_t cuts[] = {
            0,   8,   254, 255, 256,  257,  258,  510,     511,     512,
            513, 767, 768, 769, 1023, 1024, 1025, end - 2, end - 1, end};
        for (const auto cut : cuts) {
            while (cursor < cut) {
                VF_CHECK(reference.apply_change(fixture.original[cursor++]) ==
                         OK);
            }
            ObservationSnapshot expected, actual;
            VF_CHECK(reference.snapshot(expected) == OK &&
                     fixture.host.snapshot_at(cut, actual) == OK &&
                     same_snapshot(expected, actual));
            if (cut == 257) {
                // The deep branch is gone. Its parent and sibling survive.
                VF_CHECK(actual.controls.size() == 2 &&
                         actual.controls[0].identity == root &&
                         actual.controls[1].identity == survivor &&
                         actual.controls[1].parent == root);
            }
        }

        ObservationSnapshot final_snapshot;
        VF_CHECK(reference.snapshot(final_snapshot) == OK);
        Records read;
        for (const auto cut : cuts) {
            VF_CHECK(fixture.host.changes_since(cut, read) == OK);
            compare_records(fixture, read, cut, end);
            ObservationSnapshot actual;
            VF_CHECK(fixture.host.snapshot_and_changes_since(cut, actual,
                                                             read) == OK &&
                     same_snapshot(final_snapshot, actual));
            compare_records(fixture, read, cut, end);
        }

        verify_pages(fixture, 0, end, 37);
        verify_pages(fixture, 254, 258, 3);
        verify_pages(fixture, 511, 513, 1);
        verify_pages(fixture, 767, 1025, 256);
        verify_pages(fixture, end, end, 1);
        return final_snapshot;
    }

    void check_transport_metadata(const ObservationTransportPage& page,
                                  Decision decision, ObservationIdentity window,
                                  std::size_t revision, std::size_t through,
                                  std::size_t count) {
        VF_CHECK(page.decision.decision == decision &&
                 page.decision.rejection == Rejection::NONE &&
                 page.decision.window == window &&
                 page.decision.revision == revision);
        VF_CHECK(page.batch.decision == decision &&
                 page.batch.rejection == Rejection::NONE &&
                 page.batch.window == window &&
                 page.batch.frames.size() == count);
        VF_CHECK(page.through == through &&
                 page.has_more() ==
                     (decision == Decision::CHANGES && revision < through));
    }

    void verify_transport_changes(const Fixture& fixture,
                                  const ObservationSessionAccessPolicy& policy,
                                  std::size_t after, std::size_t end) {
        const ObservationTransportPublisher publisher(fixture.host);
        ObservationSessionHello hello;
        hello.last_window = fixture.initial.window;
        hello.last_revision = after;
        ObservationTransportPage page;
        // A full catch-up pins the host's latest revision on the first call.
        auto through = end == fixture.original.size() ? 0 : end;
        do {
            const auto count =
                (std::min)(OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES, end - after);
            VF_CHECK(publisher.prepare_page(hello, policy, page, through) ==
                     OK);
            check_transport_metadata(page, Decision::CHANGES, hello.last_window,
                                     after + count, end, count);
            for (std::size_t i = 0; i < count; ++i) {
                const auto& original = fixture.original[after + i];
                const auto& frame = page.batch.frames[i];
                std::vector<std::uint8_t> expected;
                ObservationChange decoded;
                VF_CHECK(observation_wire_encode_change(
                             hello.last_window, original, expected) == OK &&
                         frame == expected &&
                         observation_wire_decode_change(
                             frame.data(), frame.size(), decoded) == OK &&
                         same_change(decoded, original));
            }
            after += count;
            hello.last_revision = page.decision.revision;
            through = page.through;
        } while (after < end);
    }

    void verify_transport_snapshot(const Fixture& fixture,
                                   const ObservationSessionHello& hello,
                                   const ObservationSessionAccessPolicy& policy,
                                   const ObservationSnapshot& original,
                                   ObservationRevision through) {
        const ObservationTransportPublisher publisher(fixture.host);
        ObservationSnapshot expected, decoded;
        ObservationTransportPage page;
        VF_CHECK(observation_session_filter_snapshot(original, policy,
                                                     expected) == OK);
        VF_CHECK(publisher.prepare_page(hello, policy, page, through) == OK);
        check_transport_metadata(page, Decision::SNAPSHOT, expected.window,
                                 expected.revision, expected.revision, 1);
        const auto& frame = page.batch.frames.front();
        std::vector<std::uint8_t> bytes;
        VF_CHECK(observation_wire_encode_snapshot(expected, bytes) == OK &&
                 frame == bytes &&
                 observation_wire_decode_snapshot(frame.data(), frame.size(),
                                                  decoded) == OK &&
                 same_snapshot(decoded, expected));
    }
}  // namespace

int main() {
    Fixture fixture;
    const std::string utf8 = "\xc3\xa9\xe4\xb8\xad\xf0\x9f\x8e\xb5";
    std::string wide_utf8;
    for (int i = 0; i < 384; ++i) {
        wide_utf8 += utf8;
    }
    // The wire codec and in-process model both use explicit lengths.
    const char binary_name[] = "key\0variant";
    const char binary_value[] = "value\0suffix";
    const std::string name_with_nul(binary_name, sizeof(binary_name) - 1);
    const auto value_with_nul =
        std::string(binary_value, sizeof(binary_value) - 1) + utf8;
    const auto root = fixture.add(OBSERVATION_ROOT, "panel");
    const auto survivor = fixture.add(root, utf8);
    const auto branch = fixture.add(root, "branch");
    auto leaf = branch;
    for (int i = 0; i < 6; ++i) {
        leaf = fixture.add(leaf, "child");
    }
    fixture.property(leaf, name_with_nul, value_with_nul);
    fixture.property(survivor, "key", "");

    const auto grow = [&](std::size_t end) {
        while (fixture.original.size() < end) {
            const auto count = fixture.original.size();
            if (count % 5 == 0) {
                fixture.action(survivor, count % 10 == 0 ? utf8 : "click");
            } else {
                fixture.property(survivor, "progress", std::to_string(count));
            }
        }
    };

    grow(254);
    fixture.property(leaf, name_with_nul, value_with_nul + wide_utf8);
    fixture.action(leaf, wide_utf8);
    fixture.remove(branch);
    const auto replacement = fixture.add(root, wide_utf8);
    grow(511);
    fixture.property(replacement, wide_utf8, "");
    fixture.property(replacement, wide_utf8, value_with_nul);
    grow(1023);
    fixture.action(replacement, utf8);
    fixture.remove(replacement);
    // The restricted policy must omit this separate live control.
    fixture.add(OBSERVATION_ROOT, "unshared");
    grow(1056);
    const auto before_names = fixture.original.size();
    fixture.property(survivor, name_with_nul, value_with_nul);
    fixture.property(survivor, "key", "plain");

    const auto expected = verify_reads(fixture, root, survivor);
    ObservationSessionAccessPolicy full;
    full.sharing_enabled = true;
    verify_transport_snapshot(fixture, {}, full, expected, 0);
    const auto end = fixture.original.size();
    verify_transport_changes(fixture, full, 0, end);
    verify_transport_changes(fixture, full, 253, 515);
    verify_transport_changes(fixture, full, end, end);

    ObservationSessionAccessPolicy selected;
    selected.sharing_enabled = true;
    selected.visible_controls.push_back(survivor);
    selected.hidden_properties.push_back("key");
    verify_transport_changes(fixture, selected, before_names, before_names + 1);

    // A property name with a NUL is distinct from its prefix, even when
    // the policy is matched before retained changes are decoded.
    ObservationSessionHello resume;
    resume.last_window = fixture.initial.window;
    resume.last_revision = before_names;
    selected.hidden_properties.back() = name_with_nul;
    verify_transport_snapshot(fixture, resume, selected, expected,
                              before_names + 1);
    return 0;
}
