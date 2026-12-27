// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>
#include <utility>

#include "../remote/stream.hpp"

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
    using Bytes = std::vector<std::uint8_t>;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto INVALID_STATE = ErrorCode::INVALID_STATE;
    constexpr auto PROTOCOL = ErrorCode::PROTOCOL_ERROR;
    constexpr auto LOST = ErrorCode::TRANSPORT_FAILED;
    constexpr ObservationIdentity WINDOW = 590;
    constexpr std::uint64_t FIRST = 65;
    constexpr std::uint64_t SECOND = 66;

    Message position(Kind kind, std::uint64_t session,
                     ObservationRevision revision,
                     ObservationIdentity window = WINDOW) {
        Message message;
        message.kind = kind;
        message.session = session;
        message.window = window;
        message.revision = revision;
        return message;
    }

    Bytes encode(const Message& message) {
        Bytes bytes;
        VF_CHECK(observation_read_only_encode(message, bytes) == OK);
        return bytes;
    }

    Message decode(const Bytes& bytes) {
        Message message;
        VF_CHECK(observation_read_only_decode(bytes, message) == OK);
        return message;
    }

    void expect(const Message& actual, Kind kind, std::uint64_t session,
                ObservationRevision revision,
                ObservationIdentity window = WINDOW) {
        VF_CHECK(actual.kind == kind && actual.session == session &&
                 actual.revision == revision && actual.window == window);
    }

    class Script final : public RemoteChannel {
    public:
        std::deque<Bytes> in;
        std::vector<Bytes> out;
        bool fail_send = false;

        ErrorCode send(const Bytes& bytes,
                       unsigned timeout_ms) noexcept override {
            VF_CHECK(timeout_ms && timeout_ms <= 4000);
            if (fail_send) {
                return LOST;
            }
            try {
                out.push_back(bytes);
                return OK;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        ErrorCode receive(Bytes& bytes, unsigned timeout_ms) noexcept override {
            VF_CHECK(timeout_ms && timeout_ms <= 4000);
            if (in.empty()) {
                return LOST;
            }
            bytes = std::move(in.front());
            in.pop_front();
            return OK;
        }

        void offer(Kind kind, std::uint64_t session,
                   ObservationRevision revision) {
            auto message = position(kind, session, revision);
            if (kind == Kind::SNAPSHOT) {
                // Include a size to ensure ACK constructs a fresh VFRO record.
                message.width = 640;
                message.height = 420;
            }
            in.push_back(encode(message));
        }

        void snapshot(ObservationRevision revision, const char* text) {
            ObservationSnapshot state;
            state.window = WINDOW;
            state.revision = revision;
            ObservationControl control;
            control.identity = 10;
            control.type = "label";
            control.properties.push_back({"text", text});
            state.controls.push_back(std::move(control));
            Bytes bytes;
            VF_CHECK(observation_wire_encode_snapshot(state, bytes) == OK);
            in.push_back(std::move(bytes));
        }

        void change(ObservationRevision revision, const char* text) {
            ObservationChange change;
            change.window = WINDOW;
            change.revision = revision;
            change.identity = 10;
            change.kind = ObservationChangeKind::PROPERTY;
            change.property_name = "text";
            change.property_value = text;
            Bytes bytes;
            VF_CHECK(observation_wire_encode_change(WINDOW, change, bytes) ==
                     OK);
            in.push_back(std::move(bytes));
        }
    };

    void expect_view(const remote::Replica& replica,
                     ObservationRevision revision, const char* text) {
        const auto& state = replica.snapshot();
        VF_CHECK(state.window == WINDOW && state.revision == revision);
        VF_CHECK(state.controls.size() == 1 &&
                 state.controls.front().properties.size() == 1 &&
                 state.controls.front().properties.front().value == text);
    }

    void first_page(remote::Replica& replica, Script& channel) {
        Message result;
        VF_CHECK(replica.begin(channel) == OK && channel.out.size() == 1);
        const auto hello = decode(channel.out.front());
        expect(hello, Kind::HELLO, 0, 0, 0);
        VF_CHECK(!hello.supported_types.empty());
        channel.offer(Kind::SNAPSHOT, FIRST, 1);
        channel.snapshot(1, "ready");
        VF_CHECK(replica.receive(channel, result) == OK);
        expect(result, Kind::SNAPSHOT, FIRST, 1);
        VF_CHECK(result.width == 640 && result.height == 420);
        expect_view(replica, 1, "ready");
        VF_CHECK(channel.out.size() == 1);
        VF_CHECK(replica.receive(channel, result) == INVALID_STATE);
        VF_CHECK(replica.acknowledge(channel) == OK && channel.out.size() == 2);
        expect(decode(channel.out.back()), Kind::APPLIED, FIRST, 1);
        VF_CHECK(replica.acknowledge(channel) == INVALID_STATE);
    }

    void resume_and_finish() {
        remote::Replica replica;
        Script first, second;
        VF_CHECK(replica.snapshot().window == OBSERVATION_ROOT);
        first_page(replica, first);
        Message result;
        VF_CHECK(replica.receive(first, result) == LOST);
        VF_CHECK(replica.begin(second) == OK && second.out.size() == 1);
        expect(decode(second.out.front()), Kind::HELLO, FIRST, 1);
        second.offer(Kind::CHANGES, SECOND, 2);
        second.change(2, "running");
        VF_CHECK(replica.receive(second, result) == OK);
        expect_view(replica, 2, "running");
        VF_CHECK(replica.acknowledge(first) == INVALID_STATE);
        VF_CHECK(second.out.size() == 1);
        VF_CHECK(replica.acknowledge(second) == OK);
        expect(decode(second.out.back()), Kind::APPLIED, SECOND, 2);

        const auto* controls = replica.snapshot().controls.data();
        second.offer(Kind::CHANGES, SECOND, 2);
        VF_CHECK(replica.receive(second, result) == OK);
        expect(result, Kind::CHANGES, SECOND, 2);
        VF_CHECK(replica.snapshot().controls.data() == controls);
        VF_CHECK(replica.acknowledge(second) == OK);

        second.offer(Kind::FINISH, SECOND, 2);
        VF_CHECK(replica.receive(second, result) == OK);
        expect(result, Kind::FINISH, SECOND, 2);
        VF_CHECK(replica.snapshot().controls.data() == controls);
        VF_CHECK(replica.acknowledge(second) == OK);
        expect(decode(second.out.back()), Kind::APPLIED, SECOND, 2);
        VF_CHECK(replica.receive(second, result) == INVALID_STATE);
    }

    void gaps_and_unconfirmed_state() {
        remote::Replica replica;
        Script first, second, third, fourth;
        first_page(replica, first);
        VF_CHECK(replica.begin(second) == OK);
        second.offer(Kind::CHANGES, SECOND, 3);
        second.change(3, "third");
        const auto sentinel = position(Kind::APPLIED, 9, 19);
        auto result = sentinel;
        VF_CHECK(replica.receive(second, result) == INVALID_STATE);
        expect(result, Kind::APPLIED, 9, 19);
        expect_view(replica, 1, "ready");
        VF_CHECK(second.out.size() == 2);
        expect(decode(second.out.back()), Kind::RESYNC, SECOND, 3);
        VF_CHECK(replica.begin(third) == OK);
        expect(decode(third.out.front()), Kind::HELLO, 0, 0, 0);
        third.offer(Kind::SNAPSHOT, SECOND + 1, 3);
        third.snapshot(3, "third");
        VF_CHECK(replica.receive(third, result) == OK);
        expect_view(replica, 3, "third");
        third.fail_send = true;
        VF_CHECK(replica.acknowledge(third) == LOST);
        VF_CHECK(replica.acknowledge(third) == INVALID_STATE);

        // The changed snapshot was never acknowledged. Advertise no cursor
        // and require a replacement snapshot while retaining the local state.
        VF_CHECK(replica.begin(fourth) == OK);
        expect(decode(fourth.out.front()), Kind::HELLO, 0, 0, 0);
        fourth.offer(Kind::CHANGES, SECOND + 2, 4);
        fourth.change(4, "fourth");
        VF_CHECK(replica.receive(fourth, result) == PROTOCOL);
        expect_view(replica, 3, "third");
        replica.reset();
        VF_CHECK(replica.snapshot().window == OBSERVATION_ROOT &&
                 replica.snapshot().controls.empty());
    }

    void old_session() {
        remote::Replica replica;
        Script first, retry;
        first_page(replica, first);
        VF_CHECK(replica.begin(retry) == OK);
        retry.offer(Kind::SNAPSHOT, FIRST, 2);
        retry.snapshot(2, "stale session");
        auto result = position(Kind::APPLIED, 9, 19);
        VF_CHECK(replica.receive(retry, result) == PROTOCOL);
        expect(result, Kind::APPLIED, 9, 19);
        expect_view(replica, 1, "ready");
    }

    class HostChannel final : public RemoteChannel {
    public:
        std::atomic<bool> stopping{false};
        unsigned stop_after = 1;
        std::vector<Message> offers;
        std::vector<std::size_t> frames;
        bool force_resync = false;
        Control* mutate = nullptr;
        MainWindows* owner_close = nullptr;

        ErrorCode send(const Bytes& bytes,
                       unsigned timeout_ms) noexcept override {
            VF_CHECK(timeout_ms && timeout_ms <= 4000);
            try {
                Message next;
                if (observation_read_only_decode(bytes, next) == OK) {
                    offers.push_back(std::move(next));
                    frames.push_back(0);
                } else {
                    VF_CHECK(!frames.empty());
                    if (offers.back().kind == Kind::SNAPSHOT) {
                        ObservationSnapshot filtered;
                        VF_CHECK(observation_wire_decode_snapshot(
                                     bytes.data(), bytes.size(), filtered) ==
                                 OK);
                        VF_CHECK(filtered.controls.size() == 1);
                    }
                    ++frames.back();
                }
                return OK;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        ErrorCode receive(Bytes& bytes, unsigned timeout_ms) noexcept override {
            VF_CHECK(timeout_ms && timeout_ms <= 4000 && !offers.empty());
            try {
                const auto& offer = offers.back();
                const auto kind = force_resync ? Kind::RESYNC : Kind::APPLIED;
                if (offers.size() == stop_after) {
                    stopping = true;
                }
                if (owner_close && offers.size() == 1) {
                    VF_CHECK(owner_close->close() == OK &&
                             owner_close->wait_closed() == OK);
                }
                if (mutate && offers.size() == 1) {
                    VF_CHECK(mutate->set_position({3200, 0}) == OK);
                }
                const auto reply =
                    position(kind, offer.session, offer.revision, offer.window);
                return observation_read_only_encode(reply, bytes);
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
    };

    Message hello_for(const remote::Cursor& cursor) {
        return position(Kind::HELLO, cursor.confirmed.session,
                        cursor.confirmed.revision, cursor.confirmed.window);
    }

    struct ObservedControl final : Control {};

    // Invoke --host only on an isolated Windows desktop or under Xvfb.
    void hidden_host() {
        remote::Cursor cursor;
        ObservedControl shared, local;
        MainWindows window;
        VF_CHECK(window.construct() == OK);
        VF_CHECK(window.set_size(630, 400) == OK &&
                 window.attach(shared) == OK);
        ObservationSnapshot listing;
        VF_CHECK(window.observation_snapshot(listing) == OK);
        VF_CHECK(listing.controls.size() == 1);
        ObservationSessionAccessPolicy policy;
        policy.sharing_enabled = true;
        policy.visible_controls = {listing.controls.front().identity};
        VF_CHECK(window.attach(local) == OK);

        HostChannel first;
        VF_CHECK(remote::publish(first, window, policy, Message{}, FIRST,
                                 cursor, first.stopping) == OK);
        VF_CHECK(first.offers.size() == 2 && first.frames[0] == 1);
        VF_CHECK(first.offers[0].kind == Kind::SNAPSHOT &&
                 first.offers[0].width == 630 && first.offers[0].height == 400);
        expect(first.offers[1], Kind::FINISH, FIRST, first.offers[0].revision,
               listing.window);

        const auto limit =
            static_cast<int>(OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES);
        for (int x = 1; x <= limit / 2 + 3; ++x) {
            VF_CHECK(shared.set_position({x, 0}) == OK);
        }
        VF_CHECK(window.observation_snapshot(listing) == OK);
        const auto through = listing.revision;
        HostChannel next;
        next.stop_after = 3;
        next.mutate = &shared;
        VF_CHECK(remote::publish(next, window, policy, hello_for(cursor),
                                 SECOND, cursor, next.stopping) == OK);
        VF_CHECK(next.offers.size() == 4);
        VF_CHECK(next.offers[0].kind == Kind::CHANGES &&
                 next.offers[0].revision < through);
        expect(next.offers[1], Kind::CHANGES, SECOND, through, listing.window);
        VF_CHECK(next.offers[2].kind == Kind::CHANGES &&
                 next.offers[2].revision > through);
        expect(next.offers[3], Kind::FINISH, SECOND, next.offers[2].revision,
               listing.window);

        HostChannel recovering;
        recovering.force_resync = true;
        VF_CHECK(remote::publish(recovering, window, policy, hello_for(cursor),
                                 SECOND + 1, cursor,
                                 recovering.stopping) == INVALID_STATE);
        VF_CHECK(cursor.confirmed.session == 0 && cursor.through == 0);

        HostChannel idle;
        idle.stop_after = 2;
        VF_CHECK(remote::publish(idle, window, policy, Message{}, SECOND + 2,
                                 cursor, idle.stopping) == OK);
        VF_CHECK(idle.offers.size() == 3 && idle.frames[0] == 1 &&
                 idle.frames[1] == 0);
        expect(idle.offers[1], Kind::CHANGES, SECOND + 2,
               idle.offers[0].revision, listing.window);
        expect(idle.offers[2], Kind::FINISH, SECOND + 2,
               idle.offers[0].revision, listing.window);
        // The native title bar can close before the accept loop has set
        // stopping. End the live stream at its last acknowledged cursor.
        HostChannel closing;
        closing.stop_after = 3;
        closing.owner_close = &window;
        VF_CHECK(remote::publish(closing, window, policy, Message{}, SECOND + 3,
                                 cursor, closing.stopping) == OK);
        VF_CHECK(!closing.stopping && closing.offers.size() == 2);
        expect(closing.offers[1], Kind::FINISH, SECOND + 3,
               closing.offers[0].revision, listing.window);
        VF_CHECK(window.destruct() == OK);
    }
}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--host") {
        hidden_host();
    } else {
        resume_and_finish();
        gaps_and_unconfirmed_state();
        old_session();
    }
    return 0;
}
