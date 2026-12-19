// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/observation_session.hpp>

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
    return 0;
}
