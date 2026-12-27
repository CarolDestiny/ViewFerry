// SPDX-License-Identifier: Apache-2.0

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#include <view_ferry/observation_interaction_wire.hpp>
#include <view_ferry/observation_view.hpp>

#include "../remote/activity.hpp"
#include "../remote/sequence.hpp"
#include "../remote/station.hpp"
#include "../remote/stream.hpp"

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
    using remote::Endpoint;
    using remote::Replica;
    using remote::Station;
    using remote::TlsChannel;
    using remote::TlsStatistics;
    using Clock = std::chrono::steady_clock;
    using Milliseconds = std::chrono::milliseconds;
    using Message = ObservationReadOnlyMessage;
    using Kind = ObservationReadOnlyKind;
    using Bytes = std::vector<std::uint8_t>;

    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto SNAPSHOT = InteractionStatus::SNAPSHOT;
    constexpr auto APPLIED = InteractionStatus::APPLIED;
    constexpr auto DENIED = InteractionStatus::DENIED;
    constexpr unsigned IO_MS = 4000;
    constexpr unsigned PHASE_MS = 6500;

    void partial_chart_paint() {
        remote::Activity chart;
        for (unsigned i = 0; i < remote::SAMPLES + 8; ++i) {
            VF_CHECK(chart.sample() == OK);
        }
        SharedFields samples;
        VF_CHECK(chart.fields(samples) == OK &&
                 samples.size() == remote::SAMPLES);
        remote::ActivityPainter paint;
        DrawingSurface full, tiles;
        constexpr int WIDTH = 404;
        constexpr int HEIGHT = 82;
        constexpr Color PAPER{255, 255, 255, 255};
        VF_CHECK(full.reset({WIDTH, HEIGHT}, PAPER) == OK &&
                 tiles.reset({WIDTH, HEIGHT}, PAPER) == OK);
        paint.draw({{0, 0}, {WIDTH, HEIGHT}, full.context()}, samples);
        // Strips may be much narrower than the chart or a single segment.
        for (int x = 0; x < WIDTH; x += 17) {
            const auto width = x + 17 <= WIDTH ? 17 : WIDTH - x;
            VF_CHECK(tiles.context().set_clip({x, 0, width, HEIGHT}) == OK);
            paint.draw({{x, 0}, {width, HEIGHT}, tiles.context()}, samples);
        }
        VF_CHECK(std::memcmp(full.pixels(), tiles.pixels(),
                             WIDTH * HEIGHT * 4) == 0);
    }

    struct Measurement {
        TlsStatistics previous;
        Clock::time_point start;

        explicit Measurement(TlsStatistics baseline = {}) noexcept
            : previous(baseline), start(Clock::now()) {}

        void print(const char* scenario, TlsStatistics current) const noexcept {
            VF_CHECK(current.read >= previous.read &&
                     current.written >= previous.written &&
                     current.sent >= previous.sent &&
                     current.received >= previous.received);
            const auto elapsed =
                std::chrono::duration_cast<std::chrono::microseconds>(
                    Clock::now() - start);
            std::printf(
                "%s tls_to_viewer=%llu tls_to_host=%llu "
                "framed_to_viewer=%llu framed_to_host=%llu observed_us=%lld\n",
                scenario,
                static_cast<unsigned long long>(current.read - previous.read),
                static_cast<unsigned long long>(current.written -
                                                previous.written),
                static_cast<unsigned long long>(current.received -
                                                previous.received),
                static_cast<unsigned long long>(current.sent - previous.sent),
                static_cast<long long>(elapsed.count()));
            std::fflush(stdout);
        }
    };

    const std::string* field(const ObservationControl& control,
                             const char* name) noexcept {
        for (const auto& property : control.properties) {
            if (property.name == name) {
                return &property.value;
            }
        }
        return nullptr;
    }

    bool has_text(const ObservationSnapshot& snapshot, const char* type,
                  const std::string& wanted) noexcept {
        for (const auto& control : snapshot.controls) {
            const auto* text = field(control, "text");
            if (control.type == type && text && *text == wanted) {
                return true;
            }
        }
        return false;
    }

    std::string summary(unsigned count, const char* source) {
        return std::to_string(count) + " completed    /    " + source;
    }

    SharedFields chart_fields(const ObservationSnapshot& state) {
        SharedFields result;
        for (const auto& node : state.controls) {
            if (node.type == remote::ACTIVITY_TYPE) {
                for (const auto& property : node.properties) {
                    if (property.name.find(SHARED_FIELD_PREFIX) == 0) {
                        VF_CHECK(result.emplace(property.name, property.value)
                                     .second);
                    }
                }
            }
        }
        return result;
    }

    bool has_progress(const ObservationSnapshot& snapshot, unsigned count) {
        const auto wanted = std::to_string(count ? 1 + (count - 1) % 20 : 0);
        for (const auto& control : snapshot.controls) {
            const auto* value = field(control, "value");
            if (control.type == "progress_bar" && value && *value == wanted) {
                return true;
            }
        }
        return false;
    }

    void check_privacy(const ObservationSnapshot& snapshot) noexcept {
        VF_CHECK(snapshot.window != OBSERVATION_ROOT);
        for (const auto& control : snapshot.controls) {
            for (const auto& property : control.properties) {
                VF_CHECK(property.name != "error");
                VF_CHECK(property.value.find(remote::PRIVATE_NOTE) ==
                         std::string::npos);
                VF_CHECK(property.value != "Allow remote actions");
            }
        }
    }

    struct Observer {
        remote::ActivityPainter chart;
        Replica replica;
        TlsChannel channel;
        ObservationView native_view;

        ErrorCode begin(const Endpoint& endpoint, const char* role) {
            auto status =
                channel.connect(remote::credentials(endpoint, role),
                                endpoint.address, endpoint.port, IO_MS);
            if (status == OK) {
                status = replica.begin(channel, &native_view);
            }
            return status;
        }

        ErrorCode read(Message& offer) {
            const auto before = replica.snapshot().revision;
            const auto status = replica.receive(channel, offer);
            if (status != OK) {
                return status;
            }
            VF_CHECK(offer.kind != Kind::FINISH);
            const auto& state = replica.snapshot();
            check_privacy(state);
            if (offer.width) {
                VF_CHECK(native_view.set_size(offer.width, offer.height) == OK);
            }
            if (offer.kind == Kind::SNAPSHOT || before != state.revision) {
                VF_CHECK(native_view.apply(state) == OK);
            }
            return replica.acknowledge(channel);
        }

        Message until(const std::string& status_text,
                      const std::string& count_text, unsigned count) {
            const auto deadline = Clock::now() + Milliseconds(PHASE_MS);
            while (Clock::now() < deadline) {
                Message offer;
                VF_CHECK(read(offer) == OK);
                if (has_text(replica.snapshot(), "label", status_text) &&
                    has_text(replica.snapshot(), "label", count_text) &&
                    has_progress(replica.snapshot(), count)) {
                    verify_render(count_text, count);
                    return offer;
                }
            }
            VF_CHECK(false);
            return {};
        }

        void verify_render(const std::string& text, unsigned count) const {
            ObservationSnapshot rendered;
            VF_CHECK(native_view.rendered_snapshot(rendered) == OK);
            VF_CHECK(has_text(rendered, "label", text) &&
                     has_progress(rendered, count));
        }
    };

    ErrorCode command(const Endpoint& endpoint, const char* role,
                      const InteractionRequest& request,
                      InteractionResult* response) {
        TlsChannel channel;
        auto result = channel.connect(remote::credentials(endpoint, role),
                                      endpoint.address, endpoint.port, IO_MS);
        if (result != OK) {
            return result;
        }
        Bytes bytes;
        result = interaction_encode_request(request, bytes);
        if (result == OK) {
            result = channel.send(bytes, IO_MS);
        }
        if (!response || result != OK) {
            return result;
        }
        result = channel.receive(bytes, IO_MS);
        return result == OK ? interaction_decode_result(bytes.data(),
                                                        bytes.size(), *response)
                            : result;
    }

    InteractionResult query(const Endpoint& endpoint, const char* role) {
        InteractionResult result;
        VF_CHECK(command(endpoint, role, {}, &result) == OK &&
                 result.status == SNAPSHOT);
        check_privacy(result.snapshot);
        return result;
    }

    InteractionRequest operation(const InteractionResult& state,
                                 const char* name, std::uint64_t sequence) {
        InteractionRequest request;
        request.kind = InteractionKind::INVOKE;
        request.window = state.snapshot.window;
        request.identity = state.find_unique("button", name);
        request.expected_revision = state.snapshot.revision;
        request.sequence = sequence;
        request.action = "click";
        VF_CHECK(request.identity != OBSERVATION_ROOT);
        return request;
    }

    InteractionResult new_click(const Endpoint& endpoint,
                                InteractionRequest request) {
        TlsChannel channel;
        VF_CHECK(channel.connect(remote::credentials(endpoint, "controller"),
                                 endpoint.address, endpoint.port, IO_MS) == OK);
        request.sequence = remote::reserve_number(channel, IO_MS);
        VF_CHECK(request.sequence != 0);
        Bytes bytes;
        InteractionResult result;
        VF_CHECK(interaction_encode_request(request, bytes) == OK &&
                 channel.send(bytes, IO_MS) == OK &&
                 channel.receive(bytes, IO_MS) == OK &&
                 interaction_decode_result(bytes.data(), bytes.size(),
                                           result) == OK &&
                 result.sequence == request.sequence);
        return result;
    }

    InteractionResult expect(const Endpoint& endpoint, const char* role,
                             const InteractionRequest& request,
                             InteractionStatus status) {
        InteractionResult result;
        VF_CHECK(command(endpoint, role, request, &result) == OK);
        VF_CHECK(result.status == status &&
                 result.sequence == request.sequence);
        return result;
    }

    InteractionResult recover(const Endpoint& endpoint, const char* role,
                              InteractionRequest request) {
        request.kind = InteractionKind::RECEIPT;
        const auto deadline = Clock::now() + Milliseconds(PHASE_MS);
        do {
            InteractionResult result;
            VF_CHECK(command(endpoint, role, request, &result) == OK);
            VF_CHECK(result.sequence == request.sequence);
            if (result.status == APPLIED) {
                return result;
            }
            VF_CHECK(result.status == InteractionStatus::UNKNOWN ||
                     result.status == InteractionStatus::PENDING);
            std::this_thread::yield();
        } while (Clock::now() < deadline);
        VF_CHECK(false);
        return {};
    }

    Message resume(const Endpoint& endpoint, Observer& observer,
                   std::uint64_t previous_session,
                   ObservationRevision revision) {
        const auto deadline = Clock::now() + Milliseconds(PHASE_MS);
        do {
            const Measurement trial;
            auto status = observer.begin(endpoint, "viewer");
            Message offer;
            if (status == OK) {
                status = observer.read(offer);
            }
            if (status == OK) {
                VF_CHECK(offer.kind == Kind::CHANGES &&
                         offer.session != previous_session &&
                         offer.revision > revision);
                trial.print("reconnect", observer.channel.statistics());
                return offer;
            }
            // The interrupted peer may still own the observer slot until the
            // host retires the old connection. Every retry is bounded.
            VF_CHECK(status == ErrorCode::TRANSPORT_FAILED ||
                     status == ErrorCode::TRANSPORT_TIMEOUT);
            observer.channel.close();
            std::this_thread::yield();
        } while (Clock::now() < deadline);
        VF_CHECK(false);
        return {};
    }

    void check_initial(Observer& observer, const char* permission) {
        Message offer;
        VF_CHECK(observer.read(offer) == OK && offer.kind == Kind::SNAPSHOT);
        VF_CHECK(has_text(observer.replica.snapshot(), "label", permission) &&
                 has_text(observer.replica.snapshot(), "label",
                          summary(0, "Ready")) &&
                 has_progress(observer.replica.snapshot(), 0));
        observer.verify_render(summary(0, "Ready"), 0);
    }

    void check_both(const Observer& viewer, const Observer& controller,
                    const std::string& expected, unsigned count) {
        const auto& a = viewer.replica.snapshot();
        const auto& b = controller.replica.snapshot();
        VF_CHECK(a.window == b.window && a.revision == b.revision &&
                 has_text(a, "label", expected) &&
                 has_text(b, "label", expected) && has_progress(a, count) &&
                 has_progress(b, count));
        viewer.verify_render(expected, count);
        controller.verify_render(expected, count);
    }
}  // namespace

int main(int argc, char** argv) {
    VF_CHECK(argc >= 2);
    partial_chart_paint();
    Endpoint endpoint;
    endpoint.directory = argv[1];
    endpoint.port = 0;
    Station station;
    VF_CHECK(station.start(endpoint, false, false) == OK && station.running());
    endpoint.port = station.port();
    VF_CHECK(endpoint.port > 0 && station.completed() == 0);

    std::puts("verify unauthorized certificate and paused access");
    InteractionResult unused;
    VF_CHECK(command(endpoint, "guest", {}, &unused) ==
                 ErrorCode::TRANSPORT_FAILED &&
             unused.status == InteractionStatus::UNKNOWN);
    const auto locked = query(endpoint, "controller");
    const auto paused_click = operation(locked, remote::ADVANCE, 1);
    VF_CHECK(locked.click_targets.empty());
    (void)expect(endpoint, "controller", paused_click, DENIED);
    VF_CHECK(station.completed() == 0);

    Observer viewer, controller;
    VF_CHECK(viewer.native_view.construct() == OK &&
             controller.native_view.construct() == OK);
    // One client knows how to paint the type. The other must preserve the
    // same filtered state even while showing an unsupported-type label.
    VF_CHECK(controller.native_view.register_painter(remote::ACTIVITY_TYPE,
                                                     controller.chart) == OK);
    const Measurement first;
    VF_CHECK(viewer.begin(endpoint, "viewer") == OK);
    check_initial(viewer, remote::LOCKED);
    VF_CHECK(viewer.replica.snapshot().window != locked.snapshot.window);
    first.print("initial", viewer.channel.statistics());
    VF_CHECK(controller.begin(endpoint, "controller") == OK);
    check_initial(controller, remote::LOCKED);
    VF_CHECK(viewer.native_view.placeholder_count() == 1 &&
             controller.native_view.placeholder_count() == 0);
    const auto initial_chart = chart_fields(viewer.replica.snapshot());
    VF_CHECK(initial_chart.size() == remote::SAMPLES);

    VF_CHECK(station.set_actions(true) == OK);
    (void)viewer.until(remote::ALLOWED, summary(0, "Ready"), 0);
    (void)controller.until(remote::ALLOWED, summary(0, "Ready"), 0);
    std::puts("verify viewer and agent role limits");
    const auto viewer_query = query(endpoint, "viewer");
    VF_CHECK(viewer_query.click_targets.empty());
    (void)expect(endpoint, "viewer",
                 operation(viewer_query, remote::ADVANCE, 1), DENIED);
    const auto agent_query = query(endpoint, "agent");
    const auto forbidden = operation(agent_query, remote::RESET, 1);
    const auto agent_click = operation(agent_query, remote::ADVANCE, 2);
    VF_CHECK(agent_query.can_click(agent_click.identity) &&
             !agent_query.can_click(forbidden.identity));
    (void)expect(endpoint, "agent", forbidden, DENIED);

    const auto allowed = query(endpoint, "controller");
    const auto controller_click = operation(allowed, remote::ADVANCE, 2);
    const auto controller_reset = operation(allowed, remote::RESET, 3);
    VF_CHECK(allowed.can_click(controller_click.identity) &&
             allowed.can_click(controller_reset.identity));
    const Measurement update(viewer.channel.statistics());
    const auto applied =
        expect(endpoint, "controller", controller_click, APPLIED);
    VF_CHECK(applied.action_revision > controller_click.expected_revision &&
             applied.result_revision >= applied.action_revision);
    const auto after_click =
        viewer.until(remote::ALLOWED, summary(1, "Controller"), 1);
    VF_CHECK(after_click.kind == Kind::CHANGES);
    update.print("single_task_update", viewer.channel.statistics());
    (void)controller.until(remote::ALLOWED, summary(1, "Controller"), 1);
    check_both(viewer, controller, summary(1, "Controller"), 1);
    const auto next_chart = chart_fields(viewer.replica.snapshot());
    VF_CHECK(next_chart == chart_fields(controller.replica.snapshot()) &&
             next_chart.size() == initial_chart.size());
    unsigned changes = 0;
    for (const auto& sample : next_chart) {
        VF_CHECK(initial_chart.count(sample.first));
        if (initial_chart.at(sample.first) != sample.second) {
            VF_CHECK(sample.first == "data.s1" && sample.second == "33:49");
            ++changes;
        }
    }
    VF_CHECK(changes == 1);
    const auto duplicate =
        expect(endpoint, "controller", controller_click, APPLIED);
    VF_CHECK(duplicate.action_revision == applied.action_revision &&
             duplicate.result_revision == applied.result_revision &&
             station.completed() == 1);

    auto stale = controller_click;
    stale.sequence = 3;
    (void)expect(endpoint, "controller", stale, InteractionStatus::STALE);
    VF_CHECK(station.completed() == 1);

    // The next empty heartbeat proves the host already processed the prior
    // page's APPLIED before the viewer closes the stream.
    const Measurement quiet(viewer.channel.statistics());
    Message idle;
    VF_CHECK(viewer.read(idle) == OK && idle.kind == Kind::CHANGES &&
             idle.revision == after_click.revision);
    const auto heartbeat_statistics = viewer.channel.statistics();
    constexpr std::uint64_t FRAMED_HEARTBEAT_BYTES = 36;
    VF_CHECK(heartbeat_statistics.sent - quiet.previous.sent ==
                 FRAMED_HEARTBEAT_BYTES &&
             heartbeat_statistics.received - quiet.previous.received ==
                 FRAMED_HEARTBEAT_BYTES);
    quiet.print("idle_heartbeat", heartbeat_statistics);

    std::puts("verify intentionally unread receipt and resumed observer");
    viewer.channel.close();
    const auto pending =
        operation(query(endpoint, "agent"), remote::ADVANCE, 2);
    VF_CHECK(command(endpoint, "agent", pending, nullptr) == OK);
    const auto receipt = recover(endpoint, "agent", pending);
    VF_CHECK(receipt.action_revision > pending.expected_revision &&
             receipt.result_revision >= receipt.action_revision &&
             station.completed() == 2);
    (void)controller.until(remote::ALLOWED, summary(2, "Agent"), 2);
    const auto resumed = resume(endpoint, viewer, idle.session, idle.revision);
    VF_CHECK(resumed.window == idle.window);
    check_both(viewer, controller, summary(2, "Agent"), 2);

    std::puts("verify revoked operation and receipt grants");
    VF_CHECK(station.set_actions(false) == OK);
    (void)viewer.until(remote::LOCKED, summary(2, "Agent"), 2);
    (void)controller.until(remote::LOCKED, summary(2, "Agent"), 2);
    const auto revoked = query(endpoint, "controller");
    VF_CHECK(revoked.click_targets.empty());
    (void)expect(endpoint, "controller", operation(revoked, remote::ADVANCE, 4),
                 DENIED);
    auto withdrawn_receipt = pending;
    withdrawn_receipt.kind = InteractionKind::RECEIPT;
    (void)expect(endpoint, "agent", withdrawn_receipt, DENIED);
    VF_CHECK(station.completed() == 2);

    std::puts("verify fresh host incarnation and snapshot");
    viewer.channel.close();
    controller.channel.close();
    station.stop();
    VF_CHECK(!station.running() && station.port() == 0);
    endpoint.port = 0;
    VF_CHECK(station.start(endpoint, true, false) == OK && station.running());
    endpoint.port = station.port();
    VF_CHECK(viewer.begin(endpoint, "viewer") == OK);
    check_initial(viewer, remote::ALLOWED);
    const auto fresh = query(endpoint, "controller");
    VF_CHECK(fresh.snapshot.window != controller_click.window);
    auto obsolete = pending;
    obsolete.sequence = 5;
    (void)expect(endpoint, "controller", obsolete,
                 InteractionStatus::UNAVAILABLE);
    VF_CHECK(station.completed() == 0);
    (void)expect(endpoint, "controller", operation(fresh, remote::ADVANCE, 6),
                 APPLIED);
    (void)viewer.until(remote::ALLOWED, summary(1, "Controller"), 1);
    VF_CHECK(station.completed() == 1);
    const auto reset_state = query(endpoint, "controller");
    (void)expect(endpoint, "controller",
                 operation(reset_state, remote::RESET, 7), APPLIED);
    (void)viewer.until(remote::ALLOWED, summary(0, "Controller"), 0);
    VF_CHECK(station.completed() == 0);

    // Two intents on one displayed revision are distinct. A repeated
    // physical click must never look like a replay of an earlier receipt.
    const auto last = query(endpoint, "controller");
    const auto same_page = operation(last, remote::ADVANCE, 0);
    const auto first_click = new_click(endpoint, same_page);
    const auto second_click = new_click(endpoint, same_page);
    VF_CHECK(first_click.status == APPLIED && first_click.sequence > 7 &&
             second_click.sequence > first_click.sequence &&
             second_click.status == InteractionStatus::STALE &&
             station.completed() == 1);
    auto late = same_page;
    late.sequence = first_click.sequence;
    late.kind = InteractionKind::RECEIPT;
    (void)expect(endpoint, "controller", late, APPLIED);
    viewer.channel.close();
    station.stop();
    return 0;
}
