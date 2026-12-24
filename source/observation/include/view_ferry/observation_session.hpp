// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_SESSION_HPP_
#define VIEW_FERRY_OBSERVATION_SESSION_HPP_

#include <cstdint>
#include <string>
#include <vector>
#include <view_ferry/error.hpp>
#include <view_ferry/observation.hpp>

namespace view_ferry {
    constexpr std::uint16_t OBSERVATION_SESSION_PROTOCOL_VERSION = 1;

    enum class ObservationSessionDecision : std::uint8_t;
    enum class ObservationSessionRejection : std::uint8_t;
    struct ObservationSessionHello;
    struct ObservationSessionHostState;
    struct ObservationSessionDecisionResult;
    enum class ObservationSessionControlRenderKind : std::uint8_t;
    struct ObservationSessionControlSupport;
    enum class ObservationSessionClientRole : std::uint8_t;
    enum class ObservationSessionConnectionState : std::uint8_t;
    enum class ObservationSessionHostLifecycleState : std::uint8_t;
    struct ObservationSessionAccessPolicy;
    struct ObservationSessionActionRequest;
    enum class ObservationSessionActionRejection : std::uint8_t;
    struct ObservationSessionActionDecision;
    struct ObservationSessionQueryRequest;
    enum class ObservationSessionQueryRejection : std::uint8_t;
    struct ObservationSessionQueryResult;
    class ObservationActionHandler;
    struct ObservationSessionActionDispatchResult;
    struct ObservationSessionActionResult;

    ErrorCode observation_session_decide(
        const ObservationSessionHello& hello,
        const ObservationSessionHostState& host,
        ObservationSessionDecisionResult& result) noexcept;

    bool observation_session_type_supported(
        const std::vector<std::string>& supported_types,
        const std::string& type) noexcept;

    ErrorCode observation_session_evaluate_controls(
        const ObservationSnapshot& snapshot,
        const std::vector<std::string>& supported_types,
        std::vector<ObservationSessionControlSupport>& result) noexcept;

    bool observation_session_role_can_act(
        ObservationSessionClientRole role) noexcept;

    ErrorCode observation_session_decide_action(
        const ObservationSessionActionRequest& request,
        const ObservationSnapshot& snapshot,
        const ObservationSessionAccessPolicy& policy,
        ObservationSessionActionDecision& result) noexcept;

    ErrorCode observation_session_query_control(
        const ObservationHost& host,
        const ObservationSessionQueryRequest& request,
        const ObservationSessionAccessPolicy& policy,
        ObservationSessionQueryResult& result) noexcept;

    ErrorCode observation_session_execute_action(
        ObservationHost& host, const ObservationSessionActionRequest& request,
        const ObservationSessionAccessPolicy& policy,
        ObservationSessionActionDecision& decision,
        ObservationChange& change) noexcept;

    ErrorCode observation_session_execute_action(
        ObservationHost& host, const ObservationSessionActionRequest& request,
        const ObservationSessionAccessPolicy& policy,
        ObservationActionHandler& handler,
        ObservationSessionActionResult& result) noexcept;

    ErrorCode observation_session_notify_action(
        const ObservationChange& change,
        ObservationActionHandler& handler) noexcept;

    ErrorCode observation_session_notify_action(
        const ObservationChange& change, ObservationActionHandler& handler,
        ObservationSessionActionDispatchResult& result) noexcept;

    ErrorCode observation_session_filter_snapshot(
        const ObservationSnapshot& snapshot,
        const ObservationSessionAccessPolicy& policy,
        ObservationSnapshot& result) noexcept;

    ErrorCode observation_session_subscribe(
        const ObservationHost& host,
        const ObservationSessionAccessPolicy& policy,
        ObservationSnapshot& result, ObservationRevision& cursor) noexcept;

    ErrorCode observation_session_filter_changes(
        const ObservationSnapshot& baseline,
        const std::vector<ObservationChange>& changes,
        const ObservationSessionAccessPolicy& policy,
        std::vector<ObservationChange>& result) noexcept;
}  // namespace view_ferry

enum class view_ferry::ObservationSessionDecision : std::uint8_t {
    SNAPSHOT,
    CHANGES,
    REJECTED,
};

enum class view_ferry::ObservationSessionRejection : std::uint8_t {
    NONE,
    UNSUPPORTED_VERSION,
    WINDOW_UNAVAILABLE,
    INVALID_REVISION,
};

struct view_ferry::ObservationSessionHello {
    std::uint16_t protocol_version = OBSERVATION_SESSION_PROTOCOL_VERSION;
    ObservationIdentity requested_window = OBSERVATION_ROOT;
    ObservationIdentity last_window = OBSERVATION_ROOT;
    ObservationRevision last_revision = 0;
};

struct view_ferry::ObservationSessionHostState {
    std::uint16_t protocol_version = OBSERVATION_SESSION_PROTOCOL_VERSION;
    ObservationIdentity window = OBSERVATION_ROOT;
    ObservationRevision current_revision = 0;
    ObservationRevision first_retained_revision = 1;
};

struct view_ferry::ObservationSessionDecisionResult {
    ObservationSessionDecision decision = ObservationSessionDecision::REJECTED;
    ObservationSessionRejection rejection = ObservationSessionRejection::NONE;
    ObservationIdentity window = OBSERVATION_ROOT;
    ObservationRevision revision = 0;
};

enum class view_ferry::ObservationSessionControlRenderKind : std::uint8_t {
    NATIVE,
    UNSUPPORTED_PLACEHOLDER,
};

struct view_ferry::ObservationSessionControlSupport {
    ObservationIdentity identity = OBSERVATION_ROOT;
    bool supported = false;
    ObservationSessionControlRenderKind render_kind =
        ObservationSessionControlRenderKind::UNSUPPORTED_PLACEHOLDER;
};

enum class view_ferry::ObservationSessionClientRole : std::uint8_t {
    READ_ONLY,
    CONTROLLER,
};

enum class view_ferry::ObservationSessionConnectionState : std::uint8_t {
    OPEN,
    CLOSED,
};

enum class view_ferry::ObservationSessionHostLifecycleState : std::uint8_t {
    ACTIVE,
    CLOSED,
};

struct view_ferry::ObservationSessionAccessPolicy {
    bool sharing_enabled = false;
    std::vector<ObservationIdentity> visible_controls;
    std::vector<std::string> hidden_properties;
    std::vector<std::string> forbidden_actions;
    bool allow_focus = false;
    bool allow_text_editing = false;
};

struct view_ferry::ObservationSessionActionRequest {
    ObservationSessionClientRole role = ObservationSessionClientRole::READ_ONLY;
    ObservationSessionConnectionState connection_state =
        ObservationSessionConnectionState::OPEN;
    ObservationSessionHostLifecycleState host_state =
        ObservationSessionHostLifecycleState::ACTIVE;
    ObservationIdentity window = OBSERVATION_ROOT;
    ObservationRevision expected_revision = 0;
    ObservationIdentity identity = OBSERVATION_ROOT;
    std::string action;
};

enum class view_ferry::ObservationSessionActionRejection : std::uint8_t {
    NONE,
    READ_ONLY,
    SHARING_DISABLED,
    WINDOW_UNAVAILABLE,
    CONNECTION_CLOSED,
    HOST_CLOSED,
    STALE_STATE,
    TARGET_UNAVAILABLE,
    TARGET_NOT_VISIBLE,
    ACTION_NOT_ALLOWED,
};

struct view_ferry::ObservationSessionActionDecision {
    bool accepted = false;
    ObservationSessionActionRejection rejection =
        ObservationSessionActionRejection::NONE;
};

struct view_ferry::ObservationSessionQueryRequest {
    ObservationSessionConnectionState connection_state =
        ObservationSessionConnectionState::OPEN;
    ObservationIdentity window = OBSERVATION_ROOT;
    ObservationIdentity identity = OBSERVATION_ROOT;
};

enum class view_ferry::ObservationSessionQueryRejection : std::uint8_t {
    NONE,
    CONNECTION_CLOSED,
    WINDOW_UNAVAILABLE,
    TARGET_UNAVAILABLE,
};

struct view_ferry::ObservationSessionQueryResult {
    ErrorCode error = ErrorCode::SUCCESS;
    ObservationSessionQueryRejection rejection =
        ObservationSessionQueryRejection::NONE;
    bool found = false;
    ObservationControl control;
};

class view_ferry::ObservationActionHandler {
public:
    virtual ~ObservationActionHandler() noexcept {}

    virtual ErrorCode on_action(ObservationIdentity identity,
                                const std::string& action) noexcept = 0;
};

struct view_ferry::ObservationSessionActionDispatchResult {
    bool invoked = false;
    ErrorCode callback_error = ErrorCode::SUCCESS;
};

struct view_ferry::ObservationSessionActionResult {
    ErrorCode error = ErrorCode::SUCCESS;
    ObservationSessionActionDecision decision;
    ObservationChange change;
    bool recorded = false;
    ObservationSessionActionDispatchResult dispatch;
};

#endif  // VIEW_FERRY_OBSERVATION_SESSION_HPP_
