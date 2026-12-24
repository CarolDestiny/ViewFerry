// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cstdio>
#include <view_ferry/observation_read_only.hpp>

#define CHECK(expression)                                                 \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using Kind = ObservationReadOnlyKind;
    using Message = ObservationReadOnlyMessage;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto INVALID = ErrorCode::INVALID_ARGUMENT;
    constexpr auto GAP = ErrorCode::INVALID_STATE;

    int handshake() {
        Message hello, decoded;
        hello.session = 0x123456789abcdef0ULL;
        hello.window = 42;
        hello.revision = 256;
        hello.requested_window = 42;
        hello.supported_types = {"label", "progress_bar"};
        std::vector<std::uint8_t> bytes;
        CHECK(observation_read_only_encode(hello, bytes) == OK);
        CHECK(bytes.size() == 60 && bytes[8] == 0xf0 && bytes[15] == 0x12 &&
              bytes[25] == 1 && bytes[40] == 2);
        CHECK(observation_read_only_decode(bytes, decoded) == OK &&
              decoded.supported_types == hello.supported_types &&
              decoded.session == hello.session &&
              decoded.requested_window == 42);
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            CHECK(observation_read_only_decode(
                      {bytes.begin(), bytes.begin() + i}, decoded) == INVALID);
        }
        for (auto offset : {0, 6, 7, 40, 41, 42}) {
            auto bad = bytes;
            bad[offset] = offset == 42 ? 0 : 255;
            CHECK(observation_read_only_decode(bad, decoded) == INVALID);
        }
        bytes.push_back(0);
        CHECK(observation_read_only_decode(bytes, decoded) == INVALID &&
              decoded.supported_types == hello.supported_types);
        hello.supported_types.push_back("label");
        CHECK(observation_read_only_encode(hello, bytes) == INVALID &&
              bytes.size() == 61);
        hello.supported_types.clear();
        Message confirmed = hello;
        confirmed.kind = Kind::APPLIED;
        confirmed.requested_window = 0;
        CHECK(observation_read_only_encode(confirmed, bytes) == OK &&
              bytes.size() == 32);
        ObservationSessionHello request;
        CHECK(observation_read_only_request(hello, confirmed, request) == OK &&
              request.last_revision == 256 && request.last_window == 42);
        ++confirmed.session;
        CHECK(observation_read_only_request(hello, confirmed, request) == OK &&
              request.last_revision == 0 && request.last_window == 0);
        CHECK(observation_read_only_request(confirmed, hello, request) ==
              INVALID);
        ObservationSessionHostState host;
        host.window = 42;
        host.current_revision = 256;
        for (auto kind : {Kind::UNSUPPORTED_VERSION, Kind::WINDOW_UNAVAILABLE,
                          Kind::INVALID_REVISION}) {
            ObservationSessionDecisionResult decision;
            request.protocol_version =
                kind == Kind::UNSUPPORTED_VERSION ? 2 : 1;
            request.requested_window =
                kind == Kind::WINDOW_UNAVAILABLE ? 5 : 42;
            request.last_revision = kind == Kind::INVALID_REVISION ? 257 : 0;
            CHECK(observation_session_decide(request, host, decision) == OK);
            CHECK(observation_read_only_offer(2, decision, decoded) == OK &&
                  decoded.kind == kind);
            CHECK(observation_read_only_encode(decoded, bytes) == OK &&
                  observation_read_only_decode(bytes, decoded) == OK &&
                  decoded.kind == kind);
        }
        return 0;
    }

    int recovery() {
        ObservationHost host;
        ObservationIdentity parent, child, leaf;
        ObservationChange change;
        CHECK(host.attach(0, "panel", parent, change) == OK);
        CHECK(host.attach(parent, "custom", child, change) == OK);
        CHECK(host.attach(child, "label", leaf, change) == OK);
        ObservationSnapshot state;
        state.window = 0;
        ObservationTransportPublisher publisher(host);
        ObservationSessionHello request;
        ObservationTransportBatch batch;
        ObservationSessionDecisionResult decision;
        Message offer;
        CHECK(publisher.prepare(request, batch, decision) == OK &&
              observation_read_only_offer(11, decision, offer) == OK &&
              offer.kind == Kind::SNAPSHOT);
        std::vector<std::uint8_t> encoded;
        offer.width = 600;
        CHECK(observation_read_only_encode(offer, encoded) == INVALID);
        offer.height = 400;
        CHECK(observation_read_only_encode(offer, encoded) == OK &&
              encoded.size() == 36);
        CHECK(observation_read_only_decode(encoded, offer) == OK &&
              offer.width == 600 && offer.height == 400);
        encoded.pop_back();
        CHECK(observation_read_only_decode(encoded, offer) == INVALID);
        CHECK(observation_read_only_apply(offer, batch, state) == OK &&
              state.revision == 3);
        auto bad = batch;
        auto& data = bad.frames[0];
        std::fill_n(data.begin() + 28, 4, 255);
        CHECK(observation_read_only_apply(offer, bad, state) == INVALID);
        data = batch.frames[0];
        std::fill_n(data.begin() + 57, 4, 255);
        CHECK(observation_read_only_apply(offer, bad, state) == INVALID);
        data = batch.frames[0];
        data[40] = static_cast<std::uint8_t>(leaf);
        CHECK(observation_read_only_apply(offer, bad, state) == INVALID &&
              state.controls[0].parent == 0);
        auto cycle = state;
        cycle.controls[0].parent = leaf;
        ObservationReplica replica;
        CHECK(replica.apply_snapshot(cycle) == INVALID);
        std::reverse(state.controls.begin(), state.controls.end());
        CHECK(replica.apply_snapshot(state) == OK);
        request.last_window = state.window;
        request.last_revision = state.revision;
        CHECK(host.set_property(leaf, "text", "first", change) == OK);
        CHECK(host.set_property(leaf, "text", "second", change) == OK);
        CHECK(publisher.prepare(request, batch, decision) == OK &&
              batch.frames.size() == 2 &&
              observation_read_only_offer(12, decision, offer) == OK &&
              offer.kind == Kind::CHANGES);
        bad = batch;
        bad.frames.erase(bad.frames.begin());
        CHECK(observation_read_only_apply(offer, bad, state) == GAP &&
              state.revision == 3);
        bad = batch;
        bad.frames.back() = bad.frames.front();
        CHECK(observation_read_only_apply(offer, bad, state) == GAP &&
              state.controls[0].properties.empty());
        bad = batch;
        bad.frames.back().push_back(0);
        CHECK(observation_read_only_apply(offer, bad, state) == INVALID &&
              state.revision == 3);
        CHECK(observation_read_only_apply(offer, batch, state) == OK &&
              state.revision == 5 &&
              state.controls[0].properties.at(0).value == "second");
        request.last_revision = 5;
        CHECK(host.detach(parent, change) == OK);
        CHECK(publisher.prepare(request, batch, decision) == OK &&
              observation_read_only_offer(12, decision, offer) == OK &&
              observation_read_only_apply(offer, batch, state) == OK &&
              state.controls.empty());
        CHECK(host.snapshot(state) == OK && state.controls.empty());
        return 0;
    }
}  // namespace

int main() { return handshake() || recovery(); }
