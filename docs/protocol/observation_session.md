# Observation session boundary

**English** · [简体中文](zh/observation_session.md)

[Local read-only profile](observation_read_only.md) · [Observation wire envelope](observation_wire.md) · [Project design](../design.md)

This document defines the first remote observation session around the existing
`SNAPSHOT` and `CHANGE` frames. It does not choose TCP, WebSocket, QUIC, or an
authentication library. The transport must preserve message boundaries and
deliver frames to the session state machine in order.

## Roles

The host runs the application and remains authoritative for one window. It
owns the revision sequence, validates the control tree, and publishes logical
state. A viewer receives state and draws a local representation. A viewer has
no action channel in this first session and cannot cause an application
callback.

The session has one host and one viewer. Multiple viewers can each have an
independent session. A later interactive role can add a request channel while
keeping the host as the only executor.

## Opening a session

The transport-specific handshake carries these logical values.

| Message | Required values |
| --- | --- |
| Viewer hello | protocol version, requested window identity or a host-selected window, supported control type names, and an optional last-known window identity and revision |
| Host welcome | negotiated protocol version, new session identity, selected window identity, current host role, and the synchronization decision |

The synchronization decision is one of the following.

- `SNAPSHOT` means the host sends a complete `SNAPSHOT` frame at revision `R`.
- `CHANGES` means the host has the requested window and can continue from the
  viewer's revision. It sends every retained `CHANGE` frame with a revision
  greater than that revision.
- `REJECTED` means the requested window is unavailable or the protocol version
  cannot be supported.

The host performs the snapshot and subscription handoff on its serialized
observation path. A snapshot at `R` is followed by every change greater than
`R`, including changes that occur while the transport is opening. The viewer
applies the snapshot first and then requires consecutive revisions.

## Control capabilities

The viewer sends the logical type names it knows how to draw. The host keeps
the control type in every `ADD` record regardless of viewer capability. An
unknown type is retained in the local tree and rendered as an unsupported
control placeholder. Its properties remain inspectable only when the viewer's
policy allows them. The host does not send C++ code, pointers, HWND values,
device resources, or screenshots to make an unknown control executable.

Capability names are advisory for presentation. They do not grant permission
to invoke actions. The first session has no viewer action messages, so every
viewer is read-only.

`observation_session_evaluate_controls()` returns an explicit render kind for
each logical identity. A recognized type is `NATIVE`, while an unknown type is
`UNSUPPORTED_PLACEHOLDER`. The marker carries the original type and properties
without pretending that custom C++ drawing code can execute on the viewer.

## Sharing policy

Sharing is an explicit host decision. A host may keep the session disabled, or
enable it and select visible controls by identity. Selecting a child also
includes its ancestors so the viewer receives a valid control tree. An empty
selection after enabling sharing means all controls. The policy filters logical
snapshots and does not expose a hidden control through a screenshot.

The in-memory model distinguishes `READ_ONLY` and `CONTROLLER` roles. A
read-only role never passes the action-permission check. The controller role
only records a future permission decision. This stage still has no remote
action channel and does not execute actions.

The same policy applies to change batches. If a hidden change would leave a
revision gap in the viewer's stream, the host adapter rejects that batch and
starts a new filtered snapshot. It never silently drops a revision.

The in-memory subscription adapter captures the host baseline and its exact
revision cursor together, after applying visibility filtering. The following
batch is checked against that baseline before it is published to a viewer.

An action request is validated separately from execution. The host rejects a
malformed request, an unavailable window, a read-only role, disabled sharing,
or a hidden target. Only a visible controller request reaches a future host
executor. This decision function has no application callback side effect.

Each action request carries an `OPEN` or `CLOSED` connection state. A closed
connection is rejected as `CONNECTION_CLOSED` before action recording. This
keeps a disconnect from replaying an application side effect.

The first query surface is `observation_session_query_control()`. It accepts a
window and logical control identity and returns the control type and published
properties. It reuses the same open-connection check and reports
`WINDOW_UNAVAILABLE`, `TARGET_UNAVAILABLE`, or `CONNECTION_CLOSED` without
changing host state.

`ObservationSessionAccessPolicy::hidden_properties` removes named properties
from filtered snapshots and queries. A change to a hidden property makes the
filtered change batch invalid, requiring a new filtered snapshot instead of
leaking the value or silently creating a revision gap.

`forbidden_actions` rejects matching controller requests with
`ACTION_NOT_ALLOWED`. The structured action result reports the rejection and
does not append an action or invoke the callback.

Remote input policy starts with button actions. `allow_focus` and
`allow_text_editing` default to false, so `focus`, `set_text`, `text_input`, and
`set_selection` requests are rejected until a later protocol explicitly defines
their synchronization semantics. Local TextEdit focus, selection, composition,
undo, and redo remain local control behavior.

An action request also carries an `ACTIVE` or `CLOSED` host state. The session
owner sets `CLOSED` before destroying the host runtime. The executor then
returns `HOST_CLOSED` without calling `ObservationHost`, recording a change, or
invoking a callback.

The handler overload of `observation_session_execute_action()` returns an
`ObservationSessionActionResult`. It carries the accepted or rejected decision,
the recorded change, a `recorded` flag, and callback invocation and error
information. A callback error is returned to the caller while the accepted
change remains committed.

The in-memory executor takes a fresh host snapshot and records an `ACTION`
change only after the request is accepted. The revision check and append use
`ObservationHost::record_action_if_revision()` as one host-locked operation, so
two controllers with the same expected revision cannot both commit an action.
Rejected requests do not advance the host revision. Application callbacks
remain a later integration step.

If a control is detached after a viewer's baseline was created, a request using
the current revision is rejected as `TARGET_UNAVAILABLE`. The executor leaves
the caller's change output untouched and does not append a host action.

The callback handoff is an explicit `ObservationActionHandler` interface. The
caller notifies it after recording the accepted action. A handler error is
reported to the caller and does not rewrite the already committed logical
observation change.

Callers that need an explicit dispatch outcome can use the overload returning
`ObservationSessionActionDispatchResult`. It records whether the handler was
invoked and the callback `ErrorCode`. An invalid change leaves that result
unchanged, while a valid action with a callback error remains committed in the
observation stream. Callback failure is therefore reported as an integration
outcome and is not treated as a state rollback.

Notification itself is stateless and uses at-least-once attempt semantics. A
second call with the same `ObservationChange` invokes the handler again. A
caller that retries delivery must deduplicate by the change window and revision
or provide an idempotent handler. The session boundary does not invent a
delivery identity or silently suppress a repeated application callback.

The notification also preserves the recorded-change boundary. A host change
that occurs after `ACTION` recording and before handler notification does not
replace the pending action, and notification does not read a newer host
snapshot. The callback therefore observes the exact committed action value that
the caller chose to deliver.

Every controller request carries the revision it observed. The host compares it
with a fresh snapshot and rejects a mismatch as `STALE_STATE` before recording
or notifying the handler.

## Reconnection

Every transport connection receives a new session identity. A reconnecting
viewer may include the last window identity and revision it applied.

1. If the host still serves the same window and retains every later change, it
   chooses `CHANGES` and resumes at the next revision.
2. If the window identity changed, the host restarted, the history has a gap,
   or the viewer reports an invalid revision, the host chooses `SNAPSHOT`.
3. The viewer discards pending frames from the old session, applies the new
   snapshot or change sequence, and ignores no missing revision silently.

A disconnect stops the viewer's rendering updates. It never transfers host
authority and never triggers a retry of an application side effect.

## Closure and failure

Malformed wire frames, an unexpected window identity, a revision gap, and an
unsupported protocol version terminate the session with a diagnostic reason.
The viewer keeps its last valid local state for inspection but marks it stale.
The host continues serving its local application and other sessions.

Authentication, authorization, compression, encryption, rate limits, and
transport heartbeats remain outside this boundary. They must not change the
host-authoritative revision rules.
