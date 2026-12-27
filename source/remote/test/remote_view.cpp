// SPDX-License-Identifier: Apache-2.0

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <thread>
#include <utility>
#include <view_ferry/remote_view.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::exit(1);                                                 \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using Message = ObservationReadOnlyMessage;
    using Kind = ObservationReadOnlyKind;
    using Decision = ObservationSessionDecision;
    using Bytes = std::vector<std::uint8_t>;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto INVALID = ErrorCode::INVALID_ARGUMENT;
    constexpr auto PROTOCOL = ErrorCode::PROTOCOL_ERROR;
    constexpr auto TIMEOUT = ErrorCode::TRANSPORT_TIMEOUT;
    constexpr unsigned BUDGET_MS = 2000;
    constexpr std::uint64_t SESSION = 21;
    constexpr ObservationIdentity WINDOW = 876;

    class Channel final : public RemoteChannel {
    public:
        std::deque<Bytes> incoming;
        std::vector<Bytes> outgoing;
        std::vector<unsigned> budgets;
        ErrorCode send_error = OK;
        ErrorCode empty_error = TIMEOUT;
        unsigned send_delay_ms = 0;

        ErrorCode send(const Bytes& bytes,
                       unsigned timeout_ms) noexcept override {
            try {
                budgets.push_back(timeout_ms);
                if (send_delay_ms && outgoing.empty()) {
                    std::this_thread::sleep_for(
                        std::chrono::milliseconds(send_delay_ms));
                }
                if (send_error == OK) {
                    outgoing.push_back(bytes);
                }
                return send_error;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        ErrorCode receive(Bytes& bytes, unsigned timeout_ms) noexcept override {
            try {
                budgets.push_back(timeout_ms);
                if (incoming.empty()) {
                    return empty_error;
                }
                bytes = std::move(incoming.front());
                incoming.pop_front();
                return OK;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
    };

    Message cursor(Kind kind, ObservationRevision revision,
                   std::uint64_t session = SESSION,
                   ObservationIdentity window = WINDOW) {
        Message result;
        result.kind = kind;
        result.revision = revision;
        result.session = session;
        result.window = window;
        return result;
    }

    Bytes record(const Message& message) {
        Bytes output;
        VF_CHECK(observation_read_only_encode(message, output) == OK);
        return output;
    }

    void expect_cursor(const Message& message, const Message& expected) {
        VF_CHECK(message.kind == expected.kind &&
                 message.session == expected.session &&
                 message.window == expected.window &&
                 message.revision == expected.revision);
    }

    ObservationSnapshot initial() {
        ObservationSnapshot value;
        value.window = WINDOW;
        value.revision = 1;
        ObservationControl label;
        label.identity = 10;
        label.type = "label";
        label.properties.push_back({"text", "ready"});
        value.controls.push_back(std::move(label));
        return value;
    }

    ObservationTransportBatch snapshot_batch(const ObservationSnapshot& state) {
        ObservationTransportBatch result;
        result.decision = Decision::SNAPSHOT;
        result.window = state.window;
        result.frames.resize(1);
        VF_CHECK(observation_wire_encode_snapshot(state,
                                                  result.frames.front()) == OK);
        return result;
    }

    ObservationTransportBatch change_batch() {
        ObservationTransportBatch result;
        result.decision = Decision::CHANGES;
        result.window = WINDOW;
        ObservationChange change;
        change.revision = 2;
        change.window = WINDOW;
        change.kind = ObservationChangeKind::PROPERTY;
        change.identity = 10;
        change.property_name = "text";
        change.property_value = "running";
        result.frames.resize(2);
        VF_CHECK(observation_wire_encode_change(WINDOW, change,
                                                result.frames[0]) == OK);
        ++change.revision;
        change.property_value = "complete";
        VF_CHECK(observation_wire_encode_change(WINDOW, change,
                                                result.frames[1]) == OK);
        return result;
    }

    void expect_state(const ObservationSnapshot& state,
                      ObservationRevision revision, const char* text) {
        VF_CHECK(state.window == WINDOW && state.revision == revision &&
                 state.controls.size() == 1 &&
                 state.controls.front().identity == 10 &&
                 state.controls.front().type == "label" &&
                 state.controls.front().properties.size() == 1 &&
                 state.controls.front().properties.front().name == "text" &&
                 state.controls.front().properties.front().value == text);
    }

    void messages() {
        Channel link;
        Message hello;
        hello.supported_types = {"label"};
        VF_CHECK(remote_send_message(link, hello, BUDGET_MS) == OK);
        VF_CHECK(link.outgoing.size() == 1);
        link.incoming.push_back(link.outgoing.front());
        Message actual;
        VF_CHECK(remote_receive_message(link, actual, BUDGET_MS) == OK);
        expect_cursor(actual, hello);
        VF_CHECK(actual.supported_types == hello.supported_types);

        hello.width = 100;
        VF_CHECK(remote_send_message(link, hello, BUDGET_MS) == INVALID);
        link.incoming.push_back({0xff});
        VF_CHECK(remote_receive_message(link, actual, BUDGET_MS) == PROTOCOL);
        VF_CHECK(actual.supported_types == hello.supported_types);
        const auto calls = link.budgets.size();
        VF_CHECK(remote_receive_message(link, actual, 0) == TIMEOUT);
        VF_CHECK(link.budgets.size() == calls);
        link.send_error = ErrorCode::TRANSPORT_FAILED;
        VF_CHECK(remote_send_message(link, cursor(Kind::APPLIED, 3),
                                     BUDGET_MS) == ErrorCode::TRANSPORT_FAILED);
    }

    void sync() {
        const auto first = initial();
        const auto snapshot = snapshot_batch(first);
        auto offer = cursor(Kind::SNAPSHOT, 1);
        offer.width = 640;
        offer.height = 480;
        const auto ack = cursor(Kind::APPLIED, 1);
        Channel host;
        host.incoming.push_back(record(ack));
        host.send_delay_ms = 25;
        Message reply;
        VF_CHECK(remote_publish_page(host, offer, snapshot, reply, BUDGET_MS) ==
                 OK);
        expect_cursor(reply, ack);
        VF_CHECK(host.budgets.size() == 3 &&
                 host.budgets[1] < host.budgets[0] &&
                 host.budgets[2] <= host.budgets[1]);
        VF_CHECK(host.outgoing.size() == 2 &&
                 host.outgoing[0] == record(offer) &&
                 host.outgoing[1] == snapshot.frames[0]);

        Channel viewer;
        viewer.incoming.assign(host.outgoing.begin(), host.outgoing.end());
        ObservationSnapshot state;
        state.window = OBSERVATION_ROOT;
        Message received;
        VF_CHECK(remote_receive_page(viewer, 0, state, received, BUDGET_MS) ==
                 OK);
        VF_CHECK(viewer.outgoing.empty());
        expect_cursor(received, offer);
        VF_CHECK(received.width == 640 && received.height == 480);
        expect_state(state, 1, "ready");

        const auto changes = change_batch();
        const auto resumed = cursor(Kind::CHANGES, 3, SESSION + 1);
        viewer.incoming = {record(resumed), changes.frames[0],
                           changes.frames[1]};
        VF_CHECK(remote_receive_page(viewer, 0, state, received, BUDGET_MS) ==
                 OK);
        expect_cursor(received, resumed);
        expect_state(state, 3, "complete");

        auto heartbeat = resumed;
        viewer.incoming.push_back(record(heartbeat));
        const auto* controls = state.controls.data();
        VF_CHECK(remote_receive_page(viewer, resumed.session, state, received,
                                     BUDGET_MS) == OK);
        VF_CHECK(state.controls.data() == controls && viewer.incoming.empty());

        auto finish = resumed;
        finish.kind = Kind::FINISH;
        viewer.incoming.push_back(record(finish));
        VF_CHECK(remote_receive_page(viewer, resumed.session, state, received,
                                     BUDGET_MS) == OK);
        expect_cursor(received, finish);
        VF_CHECK(state.controls.data() == controls && viewer.outgoing.empty());
        expect_state(state, 3, "complete");
    }

    void validation() {
        auto changes = change_batch();
        const auto offer = cursor(Kind::CHANGES, 3);
        const auto sentinel = cursor(Kind::APPLIED, 91, 104);
        Message reply = sentinel;
        for (const auto& wrong :
             {cursor(Kind::APPLIED, 2), cursor(Kind::APPLIED, 3, SESSION + 1),
              cursor(Kind::RESYNC, 3, SESSION, WINDOW + 1),
              cursor(Kind::FINISH, 3)}) {
            Channel link;
            link.incoming.push_back(record(wrong));
            VF_CHECK(remote_publish_page(link, offer, changes, reply,
                                         BUDGET_MS) == PROTOCOL);
            expect_cursor(reply, sentinel);
        }

        Channel link;
        const auto resync = cursor(Kind::RESYNC, 3);
        link.incoming.push_back(record(resync));
        VF_CHECK(remote_publish_page(link, offer, changes, reply, BUDGET_MS) ==
                 OK);
        expect_cursor(reply, resync);
        auto heartbeat = changes;
        heartbeat.frames.clear();
        link.incoming.push_back(record(cursor(Kind::APPLIED, 3)));
        const auto records = link.outgoing.size();
        VF_CHECK(remote_publish_page(link, offer, heartbeat, reply,
                                     BUDGET_MS) == OK);
        VF_CHECK(link.outgoing.size() == records + 1);

        Channel invalid;
        std::swap(changes.frames[0], changes.frames[1]);
        VF_CHECK(remote_publish_page(invalid, offer, changes, reply,
                                     BUDGET_MS) == INVALID);
        VF_CHECK(invalid.budgets.empty());
        auto state = initial();
        for (const auto& wrong :
             {cursor(Kind::FINISH, 2), cursor(Kind::CHANGES, 3, SESSION + 1),
              cursor(Kind::CHANGES, 0),
              cursor(Kind::CHANGES,
                     2 + OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES)}) {
            invalid.incoming.push_back(record(wrong));
            reply = sentinel;
            VF_CHECK(remote_receive_page(invalid, SESSION, state, reply,
                                         BUDGET_MS) == PROTOCOL &&
                     invalid.incoming.empty());
            expect_cursor(reply, sentinel);
            expect_state(state, 1, "ready");
        }
        invalid.incoming.push_back(record(cursor(Kind::WINDOW_UNAVAILABLE, 1)));
        VF_CHECK(remote_receive_page(invalid, SESSION, state, reply,
                                     BUDGET_MS) == ErrorCode::PEER_REJECTED);
        expect_cursor(reply, sentinel);
    }

    void recovery() {
        auto state = initial();
        auto changes = change_batch();
        const auto offer = cursor(Kind::CHANGES, 3);
        const auto sentinel = cursor(Kind::APPLIED, 1);
        Message reply = sentinel;
        Channel link;
        link.incoming = {record(offer), changes.frames.back()};
        VF_CHECK(remote_receive_page(link, SESSION, state, reply, BUDGET_MS) ==
                 ErrorCode::INVALID_STATE);
        expect_cursor(reply, sentinel);
        expect_state(state, 1, "ready");
        VF_CHECK(link.outgoing.size() == 1 && link.incoming.empty());
        VF_CHECK(link.outgoing.front() == record(cursor(Kind::RESYNC, 3)));

        link.incoming = {record(offer), changes.frames.front()};
        VF_CHECK(remote_receive_page(link, SESSION, state, reply, BUDGET_MS) ==
                 TIMEOUT);
        expect_cursor(reply, sentinel);
        expect_state(state, 1, "ready");
        VF_CHECK(link.outgoing.size() == 1);

        link.empty_error = ErrorCode::OUT_OF_MEMORY;
        link.incoming = {record(offer), changes.frames.front()};
        VF_CHECK(remote_receive_page(link, SESSION, state, reply, BUDGET_MS) ==
                 ErrorCode::OUT_OF_MEMORY);
        expect_cursor(reply, sentinel);
        expect_state(state, 1, "ready");

        link.send_error = ErrorCode::OUT_OF_MEMORY;
        link.incoming = {record(offer), changes.frames.back()};
        VF_CHECK(remote_receive_page(link, SESSION, state, reply, BUDGET_MS) ==
                 ErrorCode::OUT_OF_MEMORY);
        expect_cursor(reply, sentinel);
        expect_state(state, 1, "ready");
        VF_CHECK(link.outgoing.size() == 1);
        link.send_error = OK;

        changes.frames.back().push_back(0);
        link.incoming = {record(offer), changes.frames.front(),
                         changes.frames.back()};
        VF_CHECK(remote_receive_page(link, SESSION, state, reply, BUDGET_MS) ==
                 PROTOCOL);
        expect_cursor(reply, sentinel);
        expect_state(state, 1, "ready");
        VF_CHECK(link.outgoing.size() == 1);

        // A frame with a valid header and invalid payload also leaves the
        // previous snapshot intact, even after an earlier change parsed.
        changes.frames.back().pop_back();
        const auto payload = OBSERVATION_WIRE_HEADER_SIZE;
        changes.frames.back()[payload] = 0xff;
        link.incoming = {record(offer), changes.frames.front(),
                         changes.frames.back()};
        VF_CHECK(remote_receive_page(link, SESSION, state, reply, BUDGET_MS) ==
                 PROTOCOL);
        expect_cursor(reply, sentinel);
        expect_state(state, 1, "ready");
    }

    void limits_and_timeout() {
        Channel link;
        const auto message = cursor(Kind::APPLIED, 1);
        link.incoming.emplace_back(REMOTE_MAX_RECORD_BYTES + 1, 0);
        Message reply = message;
        VF_CHECK(remote_receive_message(link, reply, BUDGET_MS) == PROTOCOL);
        expect_cursor(reply, message);

        const auto offer = cursor(Kind::SNAPSHOT, 1);
        const auto batch = snapshot_batch(initial());
        link.incoming.push_back(record(message));
        link.send_delay_ms = 30;
        VF_CHECK(remote_publish_page(link, offer, batch, reply, 10) == TIMEOUT);
        VF_CHECK(link.outgoing.size() <= 1 && link.incoming.size() == 1);
        expect_cursor(reply, message);
    }
}  // namespace

int main() {
    messages();
    sync();
    validation();
    recovery();
    limits_and_timeout();
    return 0;
}
