# Observation API

**English** · [简体中文](zh/README.md)

`view_ferry::ObservationHost` is a platform-independent in-memory source of window state. `view_ferry::ObservationReplica` applies a snapshot and consecutive changes without invoking application callbacks.

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/observation.hpp>`](../include/view_ferry/observation.hpp) | `view_ferry` | [`ViewFerry::observation`](../CMakeLists.txt) |
| [`<view_ferry/observation_wire.hpp>`](../include/view_ferry/observation_wire.hpp) | `view_ferry` | [`ViewFerry::observation`](../CMakeLists.txt) |
| [`<view_ferry/observation_session.hpp>`](../include/view_ferry/observation_session.hpp) | `view_ferry` | [`ViewFerry::observation`](../CMakeLists.txt) |
| [`<view_ferry/observation_transport.hpp>`](../include/view_ferry/observation_transport.hpp) | `view_ferry` | [`ViewFerry::observation`](../CMakeLists.txt) |
| [`<view_ferry/observation_read_only.hpp>`](../include/view_ferry/observation_read_only.hpp) | `view_ferry` | [`ViewFerry::observation`](../CMakeLists.txt) |
| [`<view_ferry/observation_pipe.hpp>`](../include/view_ferry/observation_pipe.hpp) | `view_ferry` | [`ViewFerry::observation`](../CMakeLists.txt) |
| [`<view_ferry/observation_interaction.hpp>`](../include/view_ferry/observation_interaction.hpp) | `view_ferry` | [`ViewFerry::observation`](../CMakeLists.txt) |
| [`<view_ferry/observation_interaction_wire.hpp>`](../include/view_ferry/observation_interaction_wire.hpp) | `view_ferry` | [`ViewFerry::observation`](../CMakeLists.txt) |

## Host-authorized interaction

The host supplies `InteractionAccess` independently. It defaults to deny.
`InteractionRequest` carries only a query, invocation or receipt lookup.
`InteractionResult::find_unique(role, name)` returns the only matching filtered
control ID or zero for missing or ambiguous names. `can_click(identity)` checks
the current snapshot. [`MainWindows::interact`](../../main_windows/docs/README.md#interact)
rechecks permission and revision before dispatch.

`InteractionAccess::clicks_enabled` can point to a host-owned
`std::atomic<bool>`. Keep the pointer fixed and its target alive until
the call returns. The window thread reads the switch at admission, so a
queued request observes revocation. When false, queries still return the
filtered tree with no click targets. Invocations and receipt lookups return
`DENIED`. A null pointer keeps the existing static grants. Revocation leaves
a callback already admitted to execution alone. The switch stays off the wire.

`interaction_encode_request`, `interaction_decode_request`,
`interaction_encode_result` and `interaction_decode_result` are synchronous
`noexcept` functions returning `ErrorCode`. They borrow inputs for the call
and preserve caller-owned outputs on failure. Invalid records return
`INVALID_ARGUMENT`. Allocation failures can return `OUT_OF_MEMORY`. See the
[VFIA protocol, example and retry rules](../../../docs/protocol/observation_interaction.md).
The in-memory `observation_session_execute_action` below does not manage
window receipts.

## Read-only viewing across processes

The Windows host calls [`MainWindows::observation_prepare_page`](../../main_windows/docs/README.md)
to filter batches. A separate process uses [ObservationView](../../observation_view/docs/README.md)
to reconstruct the controls. The control record codec is portable. The pipe
endpoint is available on Windows. See the [version 1 protocol](../../../docs/protocol/observation_read_only.md)
for capabilities, permissions, failure, deadlines and resume rules. The
[two-process example](../../../examples/docs/README.md) includes [byte measurements](../../../docs/measurements/r7_read_only.md).

## Model

An attachment receives a host-assigned `ObservationIdentity`. `OBSERVATION_ROOT` identifies the top-level parent. The host increments `ObservationRevision` for every accepted addition, removal, property change, or action record.

`ObservationSnapshot` contains the complete control list at one revision. `ObservationChange` carries the source window identity and describes one committed change. An action record is separate from the property changes that an application may produce after the action.

`ObservationReplica::apply_snapshot()` replaces its local state and accepts the next revision after the snapshot. `apply_change()` first rejects a non-matching source window, then accepts the next consecutive revision. A repeated older revision is ignored. A gap, unknown target, duplicate identity, or invalid parent returns `INVALID_STATE` and leaves the replica unchanged.

`ObservationHost::subscribe(snapshot, cursor)` copies a snapshot and its exact revision cursor as one operation. The caller can then use `changes_since(cursor, result)` and apply every returned change consecutively. The host keeps this history in memory for its own lifetime, so changes that occur after the baseline remain available while the caller completes the handoff.

### Read a fixed range in pages

```cpp
ErrorCode ObservationHost::read_page(ObservationCursor after, std::size_t limit,
                                     ObservationPage& result,
                                     ObservationRevision through = 0) const noexcept;
```

Start with the window and revision of a snapshot the reader has already
applied. The first call captures the current end under the host lock.
To finish that range even if writers keep appending, reuse `page.through`.
A subsequent call with `through = 0` starts another pass at `page.next`.

```cpp
view_ferry::ErrorCode catch_up(const view_ferry::ObservationHost& host,
                              view_ferry::ObservationReplica& replica,
                              view_ferry::ObservationCursor& applied) noexcept {
    using namespace view_ferry;
    ObservationPage page;
    do {
        const auto status = host.read_page(applied, 1000, page, page.through);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        for (const auto& change : page.changes) {
            const auto result = replica.apply_change(change);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            applied.revision = change.revision;
        }
    } while (page.has_more());
    return ErrorCode::SUCCESS;
}
```

- `changes` contains up to `limit` consecutive entries in `(after.revision, through]`.
  `next` identifies the last returned entry, or equals `after` on an empty
  read. `has_more()` refers only to this range. Advance the caller's cursor
  after applying each entry. A retry can reuse the same cursor.
- Zero limit, a missing window, future revisions or a reversed interval
  return `INVALID_ARGUMENT`. A cursor from another window returns
  `INVALID_STATE`. Allocation failure returns `OUT_OF_MEMORY`. Errors leave
  the output unchanged. A process restart requires a fresh snapshot.
- The limit counts entries. Large strings still require space. Reads do not
  trim the host log. The caller owns the page and should use independent
  result objects for concurrent reads. This is a local, unfiltered history
  API. Use the transport publisher with a host policy for external viewers.

### Replay and concurrency

`ObservationHost::snapshot_at(revision, result)` reconstructs a historical
snapshot from the retained change log. This explicit historical query
holds the host lock and returns `INVALID_ARGUMENT` for a future revision.

`ObservationHost` serializes its public operations with an internal mutex. Concurrent readers and writers on the same host receive consistent individual results, and accepted changes still receive one consecutive revision in host lock order. `ObservationReplica` applies the same protection to `apply_snapshot()`, `apply_change()`, `snapshot()`, and `revision()`. Both objects must remain alive until all callers finish. Concurrent replica changes still have to arrive in consecutive revision order because the model rejects gaps.

The module stores logical identities and values only. It does not store pointers, HWND values, device resources, or callbacks. It is an in-memory model and does not select a wire encoding or transport.

The first transport boundary is described in the [observation wire envelope](../../../docs/protocol/observation_wire.md). The host/viewer handshake, reconnect decision, and unsupported-control policy are described in the [observation session boundary](../../../docs/protocol/observation_session.md). These documents define versioned frame and session rules without adding transport dependencies to this module.

The future connection-level responsibilities are outlined in the [observation transport adapter boundary](../../../docs/protocol/observation_transport.md). It keeps connection delivery state separate from the host model and leaves socket selection to a later implementation.

`ObservationTransportConnection` is the first transport-neutral delivery seam.
The caller builds an `ObservationTransportBatch` from the session decision and
encoded observation frames. `begin()` validates the decision, frame kind,
window identity, complete wire envelope, and increasing revision order before
copying the batch. `send_next()` hands one complete frame to an
`ObservationTransportSink`. A failed sink call leaves the frame pending, so a
caller can retry the same frame or close the connection. Successful delivery
advances the connection from `SYNCHRONIZING` to `LIVE`, and a later
`acknowledge()` records the highest revision the selected transport confirms.
No socket, pipe, thread, or retry policy is selected by this interface.

After a successful acknowledgement, `ObservationTransportConnection::make_resume_hello()` creates a session hello carrying the connection window and the highest acknowledged revision. A new publisher can use that hello to request only later changes. The helper reports `INVALID_STATE` before a connection has selected a window.

The diagnostic `send_next()` overload returns `ObservationTransportSendResult`.
`DELIVERED` means one frame advanced while more remain, `COMPLETE` means the
batch is live, `RETRY_SAME_FRAME` means the sink failed and the current frame
is still pending, and `RECONNECT_REQUIRED` means the connection is new or
closed. The result also reports the pending frame count while the original
error-code-only overload remains available.

`begin()` limits an accepted batch to 1,024 frames and 64 MiB of complete
frame bytes. The limit applies before frame copies or wire decoding, so a
producer receives a bounded `INVALID_ARGUMENT` result instead of growing the
connection's pending storage without a policy.

`metrics()` returns transport-neutral counters for delivered frames and bytes,
retry attempts, and rejected batches. They describe this connection object
only. They do not claim network throughput or include transport overhead.

### Prepare one transport page

```cpp
ErrorCode ObservationTransportPublisher::prepare_page(
    const ObservationSessionHello& hello,
    const ObservationSessionAccessPolicy& policy,
    ObservationTransportPage& result,
    ObservationRevision through = 0) const noexcept;
```

Use `prepare_page` for a viewer that may have fallen behind. Pass the
host's sharing policy and the last confirmed window and revision. With
`through = 0`, the host captures the end of the current range. A change
page contains at most 1,024 complete frames and 64 MiB. Selection, size
checks and copying the accepted prefix use one host lock. Encoding the
payload runs after unlocking. The publisher never runs an action.

- Announce `page.decision`, then send `page.batch`. The announced revision
  ends this batch. Wait for its matching acknowledgement before advancing
  the cursor. Keep `page.through` locally for the next call while
  `page.has_more()` is true. Even a short page can have a successor.
- The publisher filters properties even when all controls are shared.
  Sharing off returns an empty snapshot. A hidden change or a structural
  change under a positive selection replaces the page with a current
  filtered snapshot. This resets the end to that snapshot's revision,
  which may be newer than the original range.
- Clear the confirmed cursor and end on a policy or viewer change. A
  missing or duplicate selected control returns `INVALID_ARGUMENT`.
  An empty selection with sharing on means **all** controls.
- Future or reversed range ends, invalid visible payloads and oversized
  single frames return `INVALID_ARGUMENT`. Allocation failures return
  `OUT_OF_MEMORY`. Errors preserve the entire output. A successful call can
  carry a `REJECTED` decision with no frames.
- `prepare` retains its single-batch contract, returning `INVALID_ARGUMENT`
  when the complete visible delta exceeds a limit. It checks for hidden
  changes across the range without first copying all retained values.
  Its overload without a policy grants full visibility. Use the explicit
  policy for external viewers.

See the [VFRO v1 handshake](../../../docs/protocol/observation_read_only.md)
and the [transport tests](../test/transport_pages.cpp). The optional
`--byte-limits` test allocates large property values and runs separately
from the default CTest suite.

### Payloads and wire frames

The reproducible size baseline is recorded in the [observation payload measurements](../../../docs/measurements/observation_payloads.md). It keeps logical model accounting, encoded payload bytes, complete wire-frame bytes, and future transport overhead as separate measurements.

`observation_wire_decode_header()` validates the fixed header and leaves its output unchanged on failure. `observation_wire_validate_frame()` additionally checks that the complete declared payload is present. Both functions reject invalid magic, version, kind, reserved flags, root window identities, and payloads over 16 MiB. Revision zero remains valid for an empty initial snapshot.

`observation_wire_decode_snapshot()` and `observation_wire_decode_change()` validate the declared frame kind, UTF-8 strings, field boundaries, identities, and snapshot relationships before replacing their output objects. They do not invoke application callbacks. A change frame with revision zero is rejected because only an empty snapshot may start at that revision.

`observation_wire_encode_snapshot()` and `observation_wire_encode_change()` create bounded version 1 frames from logical model objects. They validate UTF-8, identities, required fields, and the 16 MiB payload limit. The result vector is replaced only after a complete frame has been built successfully.

`observation_session_decide()` selects `SNAPSHOT`, `CHANGES`, or `REJECTED`
from a viewer hello and current host state. It selects `CHANGES` only when the
viewer identifies the current window and the requested revision is still
covered by retained history. A new viewer, a changed window, or a history gap
selects `SNAPSHOT`. Version, window, and revision rejections are returned in
the result object while malformed host state returns `INVALID_ARGUMENT`.

`observation_session_evaluate_controls()` maps every control identity in a
snapshot to a support flag from the viewer's known type names. It leaves the
snapshot's original type and properties untouched, so an unsupported control
can be shown as a placeholder without losing inspectable state. Invalid
control identities or empty types return `INVALID_ARGUMENT` and leave the
result vector unchanged.

`ObservationSessionAccessPolicy` keeps sharing opt-in at the session boundary.
`observation_session_filter_snapshot()` returns an empty control tree while
sharing is disabled. When sharing is enabled, an empty `visible_controls` list
means all controls. A non-empty list selects controls by identity and includes
their ancestors so the resulting tree remains valid. Invalid or duplicate
identities return `INVALID_ARGUMENT` without changing the result. The policy
is an in-memory boundary and does not authorize transport connections.

`ObservationSessionClientRole::READ_ONLY` cannot act. The controller role is a
permission decision only. No action channel is implemented by this module.

`observation_session_filter_changes()` applies the same policy to a
consecutive change batch. If a hidden change would create a revision gap, it
returns `INVALID_STATE` and leaves the output unchanged. The caller must send a
new filtered snapshot before continuing. Sharing-disabled batches produce an
empty change list.

`observation_session_subscribe()` adapts `ObservationHost::subscribe()` to the
same policy. It returns the filtered baseline and the host's exact revision
cursor together, so the caller can request the following full change batch and
apply the continuity check before sending it.

`observation_session_decide_action()` validates an action request without
executing it. It rejects malformed requests, unavailable windows, read-only
roles, disabled sharing, and hidden targets with a structured decision. Only a
visible `CONTROLLER` request is accepted for a later host-side execution step.

`observation_session_execute_action()` takes a fresh host snapshot, runs that
decision, and calls `ObservationHost::record_action_if_revision()` only for an
accepted request. The revision check and action append are one host-locked
operation, so two controllers carrying the same expected revision cannot both
record an action. Rejected requests leave the action output and host revision
unchanged. This records logical intent and still does not invoke an application
callback.

`ObservationActionHandler` and `observation_session_notify_action()` define the
callback handoff separately. The caller invokes the handler after the host has
recorded the accepted action. Invalid change kinds are rejected before the
handler runs, and a handler error is returned to the caller without changing
the stored observation record.

The overload that accepts `ObservationSessionActionDispatchResult` also reports
whether the handler was invoked and stores its `ErrorCode`. A valid action with
a callback error therefore remains an observable committed action while the
caller can report the integration failure separately. Invalid changes leave the
dispatch result unchanged and never invoke the handler.

Notification is intentionally stateless and at-least-once at this boundary.
Calling the function again with the same `ObservationChange` invokes the handler
again. Applications that retry delivery must deduplicate by the change window
and revision, or make their handler idempotent.

The handler receives the committed change value supplied by the caller. If the
host records another change before notification, that later state does not
rewrite the pending action or cause the notification function to take a fresh
snapshot.

Action requests carry `expected_revision`. A controller request whose expected
revision differs from the fresh host snapshot is rejected as `STALE_STATE`
before `record_action()` or the callback handoff runs.

## Errors and ownership

All operations are `noexcept` and return `ErrorCode`. Allocation failures return `OUT_OF_MEMORY`. The caller owns result objects and can reuse them after a successful call. A failed snapshot operation leaves its output unchanged.

## Verification

[`test/model.cpp`](../test/model.cpp) covers attachment identity, tree snapshots, property and action changes, removal, consecutive revision checks, duplicate revision handling, and snapshot recovery after a gap.
