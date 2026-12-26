// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <thread>

#include "host.hpp"

#define CHECK(expression)                                               \
    do {                                                                \
        if (!(expression)) {                                            \
            std::fprintf(                                               \
                stderr, "Line %d: %s (session=%llu, revision=%llu)\n",  \
                __LINE__, #expression,                                  \
                static_cast<unsigned long long>(s.session),             \
                static_cast<unsigned long long>(s.confirmed.revision)); \
            return false;                                               \
        }                                                               \
    } while (false)

namespace demo {
    namespace {
        bool backlog_test(Session& s) {
            constexpr auto PAGE = OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES;
            constexpr unsigned TAIL = 31;
            constexpr auto BACKLOG = 2 * PAGE + TAIL;
            auto& host = s.host;
            const auto baseline = s.confirmed.revision;
            const auto through = baseline + BACKLOG;
            for (std::size_t i = 0; i < BACKLOG; ++i) {
                CHECK(host.progress.set_value(static_cast<unsigned>(i % 101)) ==
                      OK);
            }
            ObservationSnapshot full;
            CHECK(host.window.observation_snapshot(full) == OK &&
                  full.revision == through);
            CHECK(s.publish(true) && s.last_offer == Kind::CHANGES &&
                  s.frames == PAGE && s.confirmed.revision == baseline + PAGE &&
                  s.pending_through == through);

            const auto previous_session = s.session;
            s.link.pipe.close();
            // These writes occur outside the range already being delivered.
            // The next catch-up must filter the two private revisions.
            CHECK(host.progress.set_value(99) == OK &&
                  host.local.set_text("Private workspace / offline") == OK &&
                  host.pause.disable() == OK);
            CHECK(s.reconnect() && s.session == previous_session + 1 &&
                  s.request.last_revision == baseline + PAGE &&
                  s.pending_through == through);
            CHECK(s.publish(true) && s.last_offer == Kind::CHANGES &&
                  s.frames == PAGE &&
                  s.confirmed.revision == baseline + 2 * PAGE &&
                  s.pending_through == through);
            CHECK(s.publish(true) && s.last_offer == Kind::CHANGES &&
                  s.frames == TAIL && s.confirmed.revision == through &&
                  s.pending_through == 0);
            CHECK(host.window.observation_snapshot(full) == OK &&
                  full.revision == through + 3);
            CHECK(s.publish(true) && s.last_offer == Kind::SNAPSHOT &&
                  s.frames == 1 && s.confirmed.revision == full.revision &&
                  s.pending_through == 0);
            std::printf(
                "backlog=%zu batches=%zu+%zu+%u resume_revision=%llu "
                "through=%llu hidden_fields=filtered final_revision=%llu\n",
                BACKLOG, PAGE, PAGE, TAIL,
                static_cast<unsigned long long>(baseline + PAGE),
                static_cast<unsigned long long>(through),
                static_cast<unsigned long long>(s.confirmed.revision));
            return true;
        }
    }  // namespace

    bool smoke_test(Session& s) {
        auto& host = s.host;
        CHECK(s.viewer.id() != ViewerProcess::host_id() && s.session == 1);
        CHECK(observation_session_type_supported(s.types, "progress_bar") &&
              !observation_session_type_supported(s.types, "transfer_rate"));
        CHECK(s.publish(true) && s.last_offer == Kind::SNAPSHOT &&
              s.frames == 1);
        std::printf(
            "host=%u viewer=%u snapshot_frame=%zu initial_down=%zu "
            "initial_up=%zu\n",
            static_cast<unsigned>(ViewerProcess::host_id()),
            static_cast<unsigned>(s.viewer.id()), s.frame_bytes, s.link.sent,
            s.link.received);
        const auto idle_down = s.link.sent;
        const auto idle_up = s.link.received;
        const auto idle_start = Clock::now();
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        CHECK(s.publish(true) && s.frames == 0 && s.link.sent == idle_down &&
              s.link.received == idle_up);
        std::printf(
            "idle_ms=%.1f idle_pipe_bytes=0\n",
            std::chrono::duration<double, std::milli>(Clock::now() - idle_start)
                .count());

        std::vector<double> samples;
        const auto start = Clock::now();
        for (unsigned i = 0; i < 100; ++i) {
            const auto sent = s.link.sent;
            const auto received = s.link.received;
            const auto revision = s.confirmed.revision;
            CHECK(host.progress.set_value(10 + (i + 1) % 90) == OK &&
                  s.publish(true));
            CHECK(s.confirmed.revision == revision + 1 && s.frames == 1 &&
                  s.last_offer == Kind::CHANGES);
            CHECK(s.frame_bytes == 52 && s.link.sent - sent == 92 &&
                  s.link.received - received == 36);
            samples.push_back(s.round_trip_us);
        }
        const auto elapsed =
            std::chrono::duration<double, std::milli>(Clock::now() - start)
                .count();
        std::sort(samples.begin(), samples.end());
        std::printf(
            "samples=%zu field=value payload=%zu frame=%zu down=%zu up=%zu "
            "total=%zu elapsed_ms=%.3f p50_us=%.1f p95_us=%.1f\n",
            samples.size(), s.frame_bytes - OBSERVATION_WIRE_HEADER_SIZE,
            s.frame_bytes, (s.link.sent - idle_down) / samples.size(),
            (s.link.received - idle_up) / samples.size(),
            s.link.sent - idle_down + s.link.received - idle_up, elapsed,
            samples[49], samples[94]);

        const auto baseline = s.confirmed.revision;
        CHECK(host.status.set_text("Recovering missed update") == OK &&
              host.progress.set_value(67) == OK);
        CHECK(s.publish(true, true) && s.session == 2 &&
              s.last_offer == Kind::SNAPSHOT &&
              s.confirmed.revision == baseline + 2);
        // Break the connection without notifying the viewer. Mutate while
        // disconnected, then require continuation from the confirmed cursor.
        s.link.pipe.close();
        CHECK(host.repeat.set_checked(false) == OK &&
              host.progress.set_value(83) == OK);
        CHECK(s.reconnect() && s.session == 3 &&
              s.request.last_revision == baseline + 2);
        CHECK(s.publish(true) && s.last_offer == Kind::CHANGES &&
              s.frames == 2 && s.confirmed.revision == baseline + 4);
        CHECK(host.local.set_text("Private workspace / changed") == OK &&
              s.publish(true) && s.last_offer == Kind::SNAPSHOT &&
              s.confirmed.revision == baseline + 5);
        CHECK(host.progress.set_value(100) == OK && s.publish(true) &&
              s.last_offer == Kind::CHANGES);
        const auto before_resize = s.confirmed.revision;
        CHECK(host.window.set_size(582, 408) == OK && s.publish(true) &&
              s.last_offer == Kind::SNAPSHOT &&
              s.confirmed.revision == before_resize && s.width == 582 &&
              s.height == 408);
        std::printf(
            "gap=snapshot reconnect=two_changes "
            "hidden_update=filtered_snapshot resize=582x408 "
            "final_revision=%llu\n",
            static_cast<unsigned long long>(s.confirmed.revision));
        return backlog_test(s) && s.finish();
    }
}  // namespace demo
