// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cstdio>
#include <view_ferry/observation_interaction_wire.hpp>
#include <view_ferry/observation_read_only.hpp>
#include <view_ferry/observation_wire.hpp>

#define CHECK(expression)                                                 \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using Bytes = std::vector<std::uint8_t>;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto INVALID = ErrorCode::INVALID_ARGUMENT;

    int query_roundtrip() {
        const Bytes query = {'V', 'F', 'I', 'A', 1, 0, 1, 1};
        Bytes encoded;
        InteractionRequest request;
        CHECK(interaction_encode_request(request, encoded) == OK);
        CHECK(encoded == query);
        request.kind = InteractionKind::INVOKE;
        request.sequence = 5;
        CHECK(interaction_decode_request(query.data(), query.size(), request) ==
              OK);
        CHECK(request.kind == InteractionKind::QUERY && !request.sequence);
        CHECK(interaction_decode_request(nullptr, query.size(), request) ==
              INVALID);
        for (std::size_t size = 0; size != query.size(); ++size) {
            CHECK(interaction_decode_request(query.data(), size, request) ==
                  INVALID);
        }
        for (auto offset : {0, 4, 5, 6, 7}) {
            auto bad = query;
            bad[offset] = 0xff;
            CHECK(interaction_decode_request(bad.data(), bad.size(), request) ==
                  INVALID);
        }
        encoded.push_back(0);
        CHECK(interaction_decode_request(encoded.data(), encoded.size(),
                                         request) == INVALID);
        request.window = 9;
        CHECK(interaction_encode_request(request, encoded) == INVALID);
        CHECK(encoded.size() == query.size() + 1 && encoded.back() == 0);
        return 0;
    }

    int invoke_and_receipt_roundtrip() {
        InteractionRequest request;
        request.sequence = 0x0102030405060708ULL;
        request.window = 37;
        request.expected_revision = 256;
        request.identity = 12;
        request.action = "set_text";
        request.argument = "\xf0\x9f\x8c\x8a";
        Bytes encoded;
        InteractionRequest decoded;
        for (auto kind : {InteractionKind::INVOKE, InteractionKind::RECEIPT}) {
            request.kind = kind;
            CHECK(interaction_encode_request(request, encoded) == OK);
            CHECK(encoded.size() == 56 && encoded[8] == 8 && encoded[15] == 1 &&
                  encoded[16] == 37 && encoded[25] == 1 && encoded[32] == 12 &&
                  encoded[40] == 8 && encoded[42] == 4);
            CHECK(interaction_decode_request(encoded.data(), encoded.size(),
                                             decoded) == OK);
            CHECK(decoded.kind == kind &&
                  decoded.sequence == request.sequence &&
                  decoded.window == 37 && decoded.identity == 12 &&
                  decoded.expected_revision == 256 &&
                  decoded.action == request.action &&
                  decoded.argument == request.argument);
            for (std::size_t size = 0; size != encoded.size(); ++size) {
                CHECK(interaction_decode_request(encoded.data(), size,
                                                 decoded) == INVALID);
            }
        }
        for (auto offset : {40, 41, 42, 43, 44, 52}) {
            auto bad = encoded;
            bad[offset] = 0xff;
            CHECK(interaction_decode_request(bad.data(), bad.size(), decoded) ==
                  INVALID);
            CHECK(decoded.action == request.action &&
                  decoded.argument == request.argument);
        }
        for (auto offset : {8, 16, 32}) {
            auto bad = encoded;
            std::fill_n(bad.begin() + offset, 8, 0);
            CHECK(interaction_decode_request(bad.data(), bad.size(), decoded) ==
                  INVALID);
        }
        request.action.assign(64, 'a');
        request.argument.assign(256, 'z');
        request.expected_revision = 0;
        CHECK(interaction_encode_request(request, encoded) == OK);
        CHECK(interaction_decode_request(encoded.data(), encoded.size(),
                                         decoded) == OK);
        request.argument.push_back('z');
        CHECK(interaction_encode_request(request, encoded) == INVALID);
        request.argument.clear();
        request.action.push_back('a');
        CHECK(interaction_encode_request(request, encoded) == INVALID);
        for (const auto* name : {"", "set text", "1click", "!", "\xc2\xa2"}) {
            request.action = name;
            CHECK(interaction_encode_request(request, encoded) == INVALID);
        }
        request.action = "click";
        for (const auto* invalid_utf8 :
             {"\xc0\xaf", "\xe2\x82", "\xed\xa0\x80", "\xf4\x90\x80\x80"}) {
            request.argument = invalid_utf8;
            CHECK(interaction_encode_request(request, encoded) == INVALID);
        }
        return 0;
    }
    int action_result_roundtrip() {
        InteractionResult reply;
        reply.sequence = 0x0102030405060708ULL;
        reply.action_revision = 256;
        reply.result_revision = 513;
        reply.status = InteractionStatus::APPLIED;
        const Bytes applied = {'V', 'F', 'I', 'A', 1, 0, 2, 2, 8, 7, 6,
                               5,   4,   3,   2,   1, 0, 1, 0, 0, 0, 0,
                               0,   0,   1,   2,   0, 0, 0, 0, 0, 0};
        Bytes encoded;
        CHECK(interaction_encode_result(reply, encoded) == OK);
        CHECK(encoded == applied);
        InteractionResult decoded;
        CHECK(interaction_decode_result(applied.data(), applied.size(),
                                        decoded) == OK);
        CHECK(decoded.status == InteractionStatus::APPLIED &&
              decoded.sequence == reply.sequence &&
              decoded.action_revision == 256 && decoded.result_revision == 513);
        for (std::size_t size = 0; size != applied.size(); ++size) {
            CHECK(interaction_decode_result(applied.data(), size, decoded) ==
                  INVALID);
        }
        reply.result_revision = 255;
        CHECK(interaction_encode_result(reply, encoded) == INVALID);
        CHECK(encoded == applied);
        for (auto offset : {8, 16, 24}) {
            auto bad = applied;
            std::fill_n(bad.begin() + offset, 8, 0);
            CHECK(interaction_decode_result(bad.data(), bad.size(), decoded) ==
                  INVALID);
        }
        for (auto status :
             {InteractionStatus::UNKNOWN, InteractionStatus::DENIED,
              InteractionStatus::INVALID_REQUEST, InteractionStatus::STALE,
              InteractionStatus::UNAVAILABLE, InteractionStatus::CONFLICT,
              InteractionStatus::PENDING}) {
            reply.status = status;
            CHECK(interaction_encode_result(reply, encoded) == INVALID);
            reply.action_revision = reply.result_revision = 0;
            CHECK(interaction_encode_result(reply, encoded) == OK);
            CHECK(encoded.size() == applied.size());
            CHECK(interaction_decode_result(encoded.data(), encoded.size(),
                                            decoded) == OK);
            CHECK(decoded.status == status &&
                  decoded.sequence == reply.sequence &&
                  decoded.action_revision == 0 &&
                  decoded.result_revision == 0 &&
                  decoded.snapshot.controls.empty() &&
                  decoded.click_targets.empty());
            reply.action_revision = 1;
        }
        return 0;
    }

    int snapshot_result_roundtrip() {
        InteractionResult reply;
        reply.status = InteractionStatus::SNAPSHOT;
        reply.snapshot.window = 17;
        reply.snapshot.revision = 42;
        ObservationControl button;
        button.identity = 10;
        button.type = "button";
        button.properties.push_back({"text", "Apply"});
        ObservationControl label;
        label.identity = 15;
        label.type = "label";
        reply.snapshot.controls = {button, label};
        reply.click_targets = {10};
        Bytes encoded;
        CHECK(interaction_encode_result(reply, encoded) == OK);
        CHECK(encoded.size() >= 48 && encoded[36] == 1 && encoded[40] == 'V' &&
              encoded[42] == 'O' && encoded.back() == 0);
        InteractionResult decoded;
        CHECK(interaction_decode_result(encoded.data(), encoded.size(),
                                        decoded) == OK);
        CHECK(decoded.status == InteractionStatus::SNAPSHOT &&
              decoded.sequence == 0 && decoded.action_revision == 0 &&
              decoded.result_revision == 0 && decoded.snapshot.window == 17 &&
              decoded.snapshot.revision == 42 &&
              decoded.snapshot.controls.size() == 2 &&
              decoded.snapshot.controls[0].type == "button" &&
              decoded.snapshot.controls[0].properties[0].name == "text" &&
              decoded.snapshot.controls[0].properties[0].value == "Apply" &&
              decoded.click_targets == reply.click_targets);
        for (std::size_t size = 0; size != encoded.size(); ++size) {
            CHECK(interaction_decode_result(encoded.data(), size, decoded) ==
                  INVALID);
        }
        for (auto offset : {7, 8, 16, 24, 32, 35, 36, 39, 40}) {
            auto bad = encoded;
            bad[offset] = 0xff;
            CHECK(interaction_decode_result(bad.data(), bad.size(), decoded) ==
                  INVALID);
        }
        for (auto invalid_id : {0, 15, 20}) {
            auto bad = encoded;
            bad[bad.size() - 8] = static_cast<std::uint8_t>(invalid_id);
            CHECK(interaction_decode_result(bad.data(), bad.size(), decoded) ==
                  INVALID);
        }
        auto duplicate = encoded;
        duplicate[36] = 2;
        duplicate.insert(duplicate.end(), encoded.end() - 8, encoded.end());
        CHECK(interaction_decode_result(duplicate.data(), duplicate.size(),
                                        decoded) == INVALID);
        const auto valid = encoded;
        for (const auto& invalid_targets :
             {std::vector<ObservationIdentity>{10, 10}, {0}, {15}, {20}}) {
            reply.click_targets = invalid_targets;
            CHECK(interaction_encode_result(reply, encoded) == INVALID);
            CHECK(encoded == valid);
        }
        reply.click_targets.clear();
        CHECK(interaction_encode_result(reply, encoded) == OK);
        CHECK(interaction_decode_result(encoded.data(), encoded.size(),
                                        decoded) == OK);
        CHECK(decoded.click_targets.empty());
        reply.status = InteractionStatus::DENIED;
        CHECK(interaction_encode_result(reply, encoded) == INVALID);
        return 0;
    }

    int protocol_separation() {
        ObservationReadOnlyMessage hello;
        Bytes encoded;
        CHECK(observation_read_only_encode(hello, encoded) == OK);
        InteractionRequest request;
        InteractionResult result;
        CHECK(interaction_decode_request(encoded.data(), encoded.size(),
                                         request) == INVALID);
        CHECK(interaction_decode_result(encoded.data(), encoded.size(),
                                        result) == INVALID);

        ObservationSnapshot snapshot;
        CHECK(observation_wire_encode_snapshot(snapshot, encoded) == OK);
        CHECK(interaction_decode_request(encoded.data(), encoded.size(),
                                         request) == INVALID);
        CHECK(interaction_decode_result(encoded.data(), encoded.size(),
                                        result) == INVALID);
        CHECK(interaction_encode_request(request, encoded) == OK);
        CHECK(observation_read_only_decode(encoded, hello) == INVALID);
        CHECK(interaction_decode_result(encoded.data(), encoded.size(),
                                        result) == INVALID);
        CHECK(interaction_encode_result(result, encoded) == OK);
        CHECK(observation_read_only_decode(encoded, hello) == INVALID);
        CHECK(interaction_decode_request(encoded.data(), encoded.size(),
                                         request) == INVALID);
        return 0;
    }
}  // namespace

int main() {
    return query_roundtrip() || invoke_and_receipt_roundtrip() ||
           action_result_roundtrip() || snapshot_result_roundtrip() ||
           protocol_separation();
}
