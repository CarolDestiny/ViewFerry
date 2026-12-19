// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <string>
#include <vector>
#include <view_ferry/observation_session.hpp>
#include <view_ferry/observation_wire.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;
    const ObservationSessionHostState host = {1, 42, 10, 4};
    ObservationSessionDecisionResult result;

    VF_CHECK(observation_session_decide({}, host, result) == ErrorCode::SUCCESS);
    VF_CHECK(result.decision == ObservationSessionDecision::SNAPSHOT &&
             result.window == 42 && result.revision == 10);

    ObservationSessionHello current = {1, 42, 42, 10};
    VF_CHECK(observation_session_decide(current, host, result) ==
             ErrorCode::SUCCESS);
    VF_CHECK(result.decision == ObservationSessionDecision::CHANGES);

    ObservationSessionHello retained = {1, 42, 42, 3};
    VF_CHECK(observation_session_decide(retained, host, result) ==
             ErrorCode::SUCCESS);
    VF_CHECK(result.decision == ObservationSessionDecision::CHANGES);

    ObservationSessionHello gap = {1, 42, 42, 1};
    VF_CHECK(observation_session_decide(gap, host, result) == ErrorCode::SUCCESS);
    VF_CHECK(result.decision == ObservationSessionDecision::SNAPSHOT);

    ObservationSessionHello changed_window = {1, 42, 7, 10};
    VF_CHECK(observation_session_decide(changed_window, host, result) ==
             ErrorCode::SUCCESS);
    VF_CHECK(result.decision == ObservationSessionDecision::SNAPSHOT);

    ObservationSessionHello bad_version = {2, 42, 42, 10};
    VF_CHECK(observation_session_decide(bad_version, host, result) ==
             ErrorCode::SUCCESS);
    VF_CHECK(result.decision == ObservationSessionDecision::REJECTED &&
             result.rejection == ObservationSessionRejection::UNSUPPORTED_VERSION);

    ObservationSessionHello bad_window = {1, 7, 42, 10};
    VF_CHECK(observation_session_decide(bad_window, host, result) ==
             ErrorCode::SUCCESS);
    VF_CHECK(result.decision == ObservationSessionDecision::REJECTED &&
             result.rejection == ObservationSessionRejection::WINDOW_UNAVAILABLE);

    ObservationSessionHello bad_revision = {1, 42, 42, 11};
    VF_CHECK(observation_session_decide(bad_revision, host, result) ==
             ErrorCode::SUCCESS);
    VF_CHECK(result.decision == ObservationSessionDecision::REJECTED &&
             result.rejection == ObservationSessionRejection::INVALID_REVISION);

    ObservationSessionHostState invalid_host = {1, 0, 10, 1};
    const auto previous = result;
    VF_CHECK(observation_session_decide({}, invalid_host, result) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(result.decision == previous.decision &&
             result.rejection == previous.rejection &&
             result.window == previous.window &&
             result.revision == previous.revision);

    ObservationSnapshot snapshot;
    snapshot.window = 42;
    ObservationControl button;
    button.identity = 1;
    button.type = "button";
    button.properties.push_back({"text", "Download"});
    snapshot.controls.push_back(button);
    ObservationControl waveform;
    waveform.identity = 2;
    waveform.type = "waveform";
    snapshot.controls.push_back(waveform);
    const std::vector<std::string> supported = {"button"};
    std::vector<ObservationSessionControlSupport> support;
    VF_CHECK(observation_session_type_supported(supported, "button"));
    VF_CHECK(!observation_session_type_supported(supported, "waveform"));
    VF_CHECK(observation_session_evaluate_controls(snapshot, supported,
                                                   support) == ErrorCode::SUCCESS);
    VF_CHECK(support.size() == 2 && support[0].identity == 1 &&
             support[0].supported &&
             support[0].render_kind ==
                 ObservationSessionControlRenderKind::NATIVE &&
             support[1].identity == 2 && !support[1].supported &&
             support[1].render_kind ==
                 ObservationSessionControlRenderKind::UNSUPPORTED_PLACEHOLDER);
    VF_CHECK(snapshot.controls[1].type == "waveform" &&
             snapshot.controls[0].properties[0].value == "Download");

    snapshot.revision = 10;
    std::vector<std::uint8_t> frame;
    const auto snapshot_result = observation_wire_encode_snapshot(snapshot, frame);
    if (snapshot_result != ErrorCode::SUCCESS) {
        std::fprintf(stderr, "snapshot encode error %u\n",
                     static_cast<unsigned>(snapshot_result));
        return 1;
    }
    VF_CHECK(frame.size() == 114);
    const auto snapshot_wire_bytes = frame.size();
    ObservationChange property;
    property.window = 42;
    property.revision = 11;
    property.identity = 1;
    property.kind = ObservationChangeKind::PROPERTY;
    property.property_name = "text";
    property.property_value = "x";
    VF_CHECK(observation_wire_encode_change(42, property, frame) ==
             ErrorCode::SUCCESS && frame.size() == 50);
    const auto property_change_wire_bytes = frame.size();
    std::printf("session_snapshot_wire_bytes=%zu\n", snapshot_wire_bytes);
    std::printf("session_property_change_wire_bytes=%zu\n",
                property_change_wire_bytes);

    ObservationSessionControlSupport previous_support = {9, true};
    support.assign(1, previous_support);
    snapshot.controls[0].identity = OBSERVATION_ROOT;
    VF_CHECK(observation_session_evaluate_controls(snapshot, supported,
                                                   support) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(support.size() == 1 && support[0].identity == 9 &&
             support[0].supported);
    return 0;
}
