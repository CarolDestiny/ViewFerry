// SPDX-License-Identifier: Apache-2.0

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>
#include <view_ferry/main_windows.hpp>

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
    constexpr auto BAD = ErrorCode::INVALID_ARGUMENT;
    constexpr unsigned FIRST_WRITES = 7;
    constexpr unsigned LATER_WRITES = 5;
    constexpr std::size_t PAGE_SIZE = 2;

    class Probe final : public Control {};

    void change_enabled(Probe& control, unsigned update) {
        VF_CHECK((update % 2 == 0 ? control.disable() : control.enable()) ==
                 OK);
    }

    void follow_page(const ObservationPage& page, ObservationIdentity source,
                     ObservationRevision baseline, ObservationIdentity control,
                     ObservationRevision through, ObservationRevision& cursor,
                     std::size_t limit) {
        VF_CHECK(page.through == through && page.next.window == source);
        VF_CHECK(page.changes.size() <= limit);
        VF_CHECK(!page.changes.empty());
        for (const auto& change : page.changes) {
            ++cursor;
            VF_CHECK(change.window == source && change.revision == cursor);
            VF_CHECK(change.kind == ObservationChangeKind::PROPERTY &&
                     change.identity == control &&
                     change.property_name == "enabled");
            VF_CHECK(change.property_value ==
                     ((cursor - baseline) % 2 ? "false" : "true"));
        }
        VF_CHECK(page.next.revision == cursor &&
                 page.has_more() == (cursor < through));
    }
}  // namespace

int main() {
    Probe control;
    MainWindows window;

    ObservationPage sentinel;
    sentinel.next = {41, 23};
    sentinel.through = 67;
    sentinel.changes.resize(1);
    sentinel.changes.front().property_value = "keep";
    const auto expect_failure = [&](ObservationCursor after, std::size_t limit,
                                    ObservationRevision through,
                                    ErrorCode status) {
        VF_CHECK(window.observation_page(after, limit, sentinel, through) ==
                 status);
        VF_CHECK(sentinel.next.window == 41 && sentinel.next.revision == 23 &&
                 sentinel.through == 67 && sentinel.changes.size() == 1 &&
                 sentinel.changes.front().property_value == "keep");
    };
    expect_failure({}, 1, 0, ErrorCode::NOT_CONSTRUCTED);

    VF_CHECK(window.construct() == OK);
    VF_CHECK(window.attach(control) == OK);
    ObservationSnapshot snapshot;
    VF_CHECK(window.observation_snapshot(snapshot) == OK);
    VF_CHECK(snapshot.window != OBSERVATION_ROOT &&
             snapshot.controls.size() == 1);
    const ObservationCursor start(snapshot.window, snapshot.revision);
    const auto identity = snapshot.controls.front().identity;
    for (unsigned i = 0; i < FIRST_WRITES; ++i) {
        change_enabled(control, i);
    }

    ObservationPage page;
    VF_CHECK(window.observation_page(start, PAGE_SIZE, page) == OK);
    const auto through = start.revision + FIRST_WRITES;
    auto cursor = start.revision;
    follow_page(page, start.window, start.revision, identity, through, cursor,
                PAGE_SIZE);

    std::mutex mutex;
    std::condition_variable changed;
    bool appended = false;
    bool resume = false;
    std::thread writer([&] {
        change_enabled(control, FIRST_WRITES);
        {
            std::unique_lock<std::mutex> lock(mutex);
            appended = true;
            changed.notify_one();
            VF_CHECK(changed.wait_for(lock, std::chrono::seconds(4),
                                      [&] { return resume; }));
        }
        for (unsigned i = 1; i < LATER_WRITES; ++i) {
            change_enabled(control, FIRST_WRITES + i);
        }
    });
    {
        std::unique_lock<std::mutex> lock(mutex);
        VF_CHECK(changed.wait_for(lock, std::chrono::seconds(4),
                                  [&] { return appended; }));
    }
    VF_CHECK(window.observation_snapshot(snapshot) == OK &&
             snapshot.revision == through + 1);

    // A newer revision is already present and the writer is still active.
    // Use the same output page to exercise replacement during continuation.
    VF_CHECK(window.observation_page(page.next, PAGE_SIZE, page,
                                     page.through) == OK);
    follow_page(page, start.window, start.revision, identity, through, cursor,
                PAGE_SIZE);
    {
        std::lock_guard<std::mutex> lock(mutex);
        resume = true;
    }
    changed.notify_one();

    while (page.has_more()) {
        VF_CHECK(window.observation_page(page.next, PAGE_SIZE, page, through) ==
                 OK);
        follow_page(page, start.window, start.revision, identity, through,
                    cursor, PAGE_SIZE);
    }
    writer.join();
    VF_CHECK(cursor == through);

    constexpr auto TAIL_LIMIT = 16u;
    VF_CHECK(window.observation_page(page.next, TAIL_LIMIT, page) == OK);
    const auto latest = through + LATER_WRITES;
    follow_page(page, start.window, start.revision, identity, latest, cursor,
                TAIL_LIMIT);
    VF_CHECK(cursor == latest && !page.has_more());

    VF_CHECK(window.observation_page(page.next, 1, page) == OK);
    VF_CHECK(!page.has_more() && page.changes.empty() &&
             page.next.window == start.window && page.next.revision == latest &&
             page.through == latest);

    expect_failure({}, 1, 0, BAD);
    expect_failure(start, 0, 0, BAD);
    expect_failure({start.window, latest + 1}, 1, 0, BAD);
    expect_failure(start, 1, latest + 1, BAD);
    expect_failure(page.next, 1, through, BAD);

    VF_CHECK(window.close() == OK && window.wait_closed() == OK);
    VF_CHECK(window.observation_page(page.next, 1, page) == OK);
    VF_CHECK(!page.has_more() && page.changes.size() == 1 &&
             page.next.window == start.window &&
             page.next.revision == latest + 1 && page.through == latest + 1 &&
             page.changes.front().kind == ObservationChangeKind::REMOVE &&
             page.changes.front().identity == identity);
    VF_CHECK(window.destruct() == OK);
    expect_failure(page.next, 1, 0, ErrorCode::NOT_CONSTRUCTED);

    VF_CHECK(window.construct() == OK);
    VF_CHECK(window.observation_snapshot(snapshot) == OK &&
             snapshot.window != start.window && snapshot.revision == 0);
    expect_failure({start.window, 0}, 1, 0, ErrorCode::INVALID_STATE);
    VF_CHECK(window.observation_page({snapshot.window, 0}, 1, page) == OK);
    VF_CHECK(!page.has_more() && page.changes.empty() &&
             page.next.window == snapshot.window && page.next.revision == 0 &&
             page.through == 0);

    VF_CHECK(window.close() == OK && window.wait_closed() == OK);
    VF_CHECK(window.destruct() == OK);
    return 0;
}
