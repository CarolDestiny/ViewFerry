// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <cstdlib>
#include <future>
#include <limits>
#include <string>
#include <thread>
#include <vector>
#include <view_ferry/observation.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::fflush(stderr);                                          \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto INVALID = ErrorCode::INVALID_ARGUMENT;

    void boundaries() {
        ObservationHost host;
        ObservationSnapshot initial;
        VF_CHECK(host.snapshot(initial) == OK);
        ObservationCursor start(initial.window, 0);
        ObservationPage page;
        VF_CHECK(host.read_page(start, 1, page) == OK && !page.has_more() &&
                 page.next.window == initial.window &&
                 page.next.revision == 0 && page.through == 0 &&
                 page.changes.empty());

        ObservationIdentity panel = 0, button = 0;
        ObservationChange change;
        VF_CHECK(host.attach(0, "panel", panel, change) == OK);
        VF_CHECK(host.attach(panel, "button", button, change) == OK);
        const std::string value(32768, 'x');
        VF_CHECK(host.set_property(button, "text", value, change) == OK);
        VF_CHECK(host.record_action(button, "click", change) == OK);
        VF_CHECK(host.detach(panel, change) == OK);
        VF_CHECK(
            host.read_page(start, 2, page) == OK && page.changes.size() == 2 &&
            page.has_more() && page.next.revision == 2 && page.through == 5 &&
            page.changes[0].type == "panel" && page.changes[1].parent == panel);

        // A failed request must leave every field and the old payload intact.
        const auto unchanged = [&] {
            return page.next.window == initial.window &&
                   page.next.revision == 2 && page.through == 5 &&
                   page.changes.size() == 2 && page.changes[1].type == "button";
        };
        ObservationHost another;
        VF_CHECK(another.read_page(page.next, 1, page) ==
                     ErrorCode::INVALID_STATE &&
                 unchanged());
        VF_CHECK(host.read_page({}, 1, page) == INVALID && unchanged());
        VF_CHECK(host.read_page(page.next, 0, page) == INVALID && unchanged());
        VF_CHECK(host.read_page(page.next, 1, page, 1) == INVALID &&
                 unchanged());
        VF_CHECK(host.read_page(page.next, 1, page, 6) == INVALID &&
                 unchanged());
        VF_CHECK(host.read_page({start.window, 6}, 1, page) == INVALID &&
                 unchanged());

        // The request and result can refer to the same object.
        VF_CHECK(host.read_page(page.next, 1, page, page.through) == OK &&
                 page.next.revision == 3 && page.changes.size() == 1 &&
                 page.changes.front().property_value == value);
        const auto largest = (std::numeric_limits<std::size_t>::max)();
        VF_CHECK(host.read_page(page.next, largest, page, 4) == OK &&
                 !page.has_more() && page.changes.size() == 1 &&
                 page.through == 4 && page.changes.front().action == "click");
        VF_CHECK(host.read_page(page.next, largest, page) == OK &&
                 !page.has_more() && page.next.revision == 5 &&
                 page.changes.size() == 1 &&
                 page.changes.front().kind == ObservationChangeKind::REMOVE);
        VF_CHECK(host.read_page(page.next, 1, page, page.through) == OK &&
                 page.changes.empty() && !page.has_more() &&
                 page.next.revision == 5);

        ObservationReplica copy;
        VF_CHECK(copy.apply_snapshot(initial) == OK);
        VF_CHECK(host.read_page(start, 1, page) == OK);
        for (;;) {
            VF_CHECK(page.changes.size() == 1 &&
                     copy.apply_change(page.changes.front()) == OK);
            if (!page.has_more()) {
                break;
            }
            VF_CHECK(host.read_page(page.next, 1, page, page.through) == OK);
        }
        ObservationSnapshot replayed;
        VF_CHECK(copy.snapshot(replayed) == OK && replayed.revision == 5 &&
                 replayed.controls.empty());
    }

    void concurrent_pages() {
        ObservationHost host;
        ObservationChange change;
        ObservationIdentity id = 0;
        VF_CHECK(host.attach(0, "progress", id, change) == OK);
        ObservationSnapshot baseline;
        ObservationRevision cursor = 0;
        VF_CHECK(host.subscribe(baseline, cursor) == OK);
        constexpr int FIRST = 265;
        constexpr int TOTAL = 8000;
        std::promise<void> ready, resume, extended;
        std::thread writer([&] {
            for (int i = 1; i <= TOTAL; ++i) {
                ObservationChange record;
                VF_CHECK(host.set_property(id, "value", std::to_string(i),
                                           record) == OK);
                if (i == FIRST) {
                    ready.set_value();
                    resume.get_future().wait();
                } else if (i == FIRST + 1) {
                    extended.set_value();
                }
            }
        });
        ready.get_future().wait();

        ObservationPage page;
        constexpr std::size_t LIMIT = 19;
        VF_CHECK(host.read_page({baseline.window, cursor}, LIMIT, page) == OK &&
                 page.through == cursor + FIRST && page.has_more());
        resume.set_value();
        extended.get_future().wait();
        const auto consume = [&] {
            VF_CHECK(page.next.window == baseline.window &&
                     !page.changes.empty() && page.changes.size() <= LIMIT);
            for (const auto& entry : page.changes) {
                ++cursor;
                VF_CHECK(entry.revision == cursor &&
                         entry.window == baseline.window &&
                         entry.identity == id &&
                         entry.property_name == "value" &&
                         entry.property_value ==
                             std::to_string(cursor - baseline.revision));
            }
            VF_CHECK(cursor == page.next.revision);
        };
        consume();
        while (page.has_more()) {
            VF_CHECK(host.read_page(page.next, LIMIT, page, page.through) ==
                         OK &&
                     page.through == baseline.revision + FIRST);
            consume();
        }
        VF_CHECK(cursor == baseline.revision + FIRST &&
                 host.revision() > cursor);
        writer.join();
        VF_CHECK(host.read_page(page.next, LIMIT, page) == OK);
        consume();
        while (page.has_more()) {
            VF_CHECK(host.read_page(page.next, LIMIT, page, page.through) ==
                     OK);
            consume();
        }
        std::vector<ObservationChange> all;
        VF_CHECK(cursor == baseline.revision + TOTAL &&
                 host.changes_since(baseline.revision, all) == OK &&
                 all.size() == TOTAL && all.back().revision == cursor);
    }
}  // namespace

int main() {
    boundaries();
    concurrent_pages();
    return 0;
}
