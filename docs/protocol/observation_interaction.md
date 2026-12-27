# Host-authorized clicks and Agent queries

**English** · [简体中文](zh/observation_interaction.md)

The [interaction example](../../examples/docs/README.md) lets a local user, a
controller process and a scripted Agent call the same `Button::on_click`.
The host runs the application. Each observer receives the permitted effects
through the [read-only stream](observation_read_only.md) or a fresh query.
Only the requester receives a receipt.

## Set up access on the host

1. Identify the peer outside the message. The example starts each child and
   verifies both pipe process IDs. Use a nonzero `InteractionAccess::client`
   unique to that principal for the lifetime of this window. Reconnect the same
   principal with the same ID. Discard outstanding work when the host process
   restarts. Window IDs are process-local.
2. Set `connection` to `OPEN` and `policy.sharing_enabled` to true. The defaults
   deny access. Set `policy.visible_controls` to the selected attachment IDs.
   An empty selection shares **all** controls, including future attachments.
   Ancestors needed for the selected tree are included. Remove sensitive
   fields with `hidden_properties`. The host log remains private.
3. A `VIEWER` can query only. Choose `CONTROLLER` or `AGENT` and explicitly
   list the permitted buttons in `click_targets`. An empty grant allows zero
   clicks. A nonempty selection must also name each target directly.
   `forbidden_actions` takes precedence. Neither focus nor editing is exposed.
4. Pass the current grant to [`MainWindows::interact`](../../source/main_windows/docs/README.md#interact)
   on each request, including receipt checks. The wire carries no role, grant,
   client ID or connection state. Do not let a peer choose any of these values.
   Refresh selection IDs after tree changes. Retire disconnected sessions
   before accepting more work. A dispatched callback may finish after a drop.

`InteractionAccess::clicks_enabled` can point to a host-owned
`std::atomic<bool>`. Keep the pointer fixed and its target alive until
the call returns. The window thread reads the switch at admission, so a
queued request observes revocation. When false, queries still return the
filtered tree with no click targets. Invocations and receipt lookups return
`DENIED`. A null pointer keeps the existing static grants. Revocation leaves
a callback already admitted to execution alone. The switch stays off the wire.

The local example uses Windows pipes. The [task station](../../examples/docs/remote_station.md) carries the same VFIA requests over optional mutual TLS. The host supplies the identity mapping and permissions.

## Query and invoke

A default `InteractionRequest` asks for a filtered `SNAPSHOT`. Each control's
`type` gives its role, `text` its name if shared, and `properties` its state.
`find_unique` returns zero for a missing, hidden, empty or ambiguous name.
`can_click` tests the advertised action list. Recheck on the host even when
the client just queried. Hiding a field removes its value. A click grant can
still reveal availability. Omit the control and grant to keep it private.

The following host-side helper uses a trusted grant and a new positive sequence.
It requires `ViewFerry::main_windows`. The [separate client](../../examples/interaction/client.cpp)
sends the same request fields over a pipe.

```cpp
#include <view_ferry/main_windows.hpp>

view_ferry::ErrorCode run_once(view_ferry::MainWindows& host,
                               const view_ferry::InteractionAccess& grant,
                               std::uint64_t sequence,
                               view_ferry::InteractionResult& reply) {
    using namespace view_ferry;
    InteractionResult state;
    const auto error = host.interact(grant, {}, state);
    if (error != ErrorCode::SUCCESS) {
        return error;
    }
    const auto id = state.find_unique("button", "Record approval");
    if (!state.can_click(id)) {
        return ErrorCode::INVALID_STATE;
    }
    InteractionRequest request;
    request.kind = InteractionKind::INVOKE;
    request.window = state.snapshot.window;
    request.identity = id;
    request.expected_revision = state.snapshot.revision;
    request.sequence = sequence;
    request.action = "click";
    return host.interact(grant, request, reply);
}
```

Check `ErrorCode` first, then the reply status. The window thread checks the
window, attachment, observed revision, role, grant, policy, action and argument.
Only `click` with an empty argument is supported. A real button must still be
attached, visible and enabled through its child hierarchy. The host can run
without displaying its top-level window. Disabling the window blocks clicks.

An accepted call records one `ACTION` before entering the callback without an
observation lock. Local input and both remote sources use the same UI thread.
The event identifies the origin. No key, pointer or focus event is synthesized.
Changes made in the callback follow the action revision. The result revision
is the host cursor at callback return, including any intervening changes.
`APPLIED` confirms callback completion. Track asynchronous work through
application state.

## Lost replies and ordering

Use strictly increasing sequence numbers per client and window. Send one
operation at a time. Keep the original fields until confirmed. On a lost reply,
reconnect and change only `kind` to `RECEIPT`. That operation never clicks.
Check the current grant before returning a saved outcome. One fixed-size
receipt per acting client is held in memory until superseded or the window
runtime is destroyed. A rejection does not consume a receipt. Allocate a new
number for a changed intent.

| Status | Meaning and next step |
| --- | --- |
| `SNAPSHOT` | Use the filtered state and allowed targets for discovery. |
| `APPLIED` | The click ran. An identical retry returns its two revisions without another callback. |
| `PENDING` | The original callback is running. Ask for its receipt later. |
| `UNKNOWN` | No matching receipt is available or a newer action superseded it. Reconcile state before deciding on any new action. Older sequences cannot run again. |
| `CONFLICT` | A retained sequence has different request fields or origin. Check the original intent. |
| `STALE` | The observed revision expired. Refresh the view and reconsider the operation. |
| `UNAVAILABLE` | The window or target differs, the button is inactive, or a callback prevents nested execution. |
| `DENIED` | Current permissions, connection, role or action prohibit the request. |
| `INVALID_REQUEST` | Correct the request shape or parameters. |

A transport failure alone says nothing about execution. Never automatically
issue a fresh sequence for an unconfirmed outcome. Cross-process restarts
require application-level reconciliation. The window log and receipts are
volatile. The number of retained receipts grows with distinct acting clients.

## VFIA v1 records

The [portable codec](../../source/observation/include/view_ferry/observation_interaction_wire.hpp)
uses little-endian integers. The common eight bytes are ASCII `VFIA`,
`u16` version 1, `u8` direction (1 request, 2 result) and `u8` kind or status.
Values follow the [public enums](../../source/observation/include/view_ferry/observation_interaction.hpp).
The complete record fits within 16 MiB plus 28 bytes. The Windows pipe adds
a four-byte length prefix. Keep VFIA separate from the VFRO endpoint.

| Record | Body in wire order |
| --- | --- |
| `QUERY` | Empty. The C++ request has zero numeric fields and empty strings. |
| `INVOKE` or `RECEIPT` | Four `u64` values for sequence, window, expected revision and target. Two `u16` byte lengths, then the action and argument bytes. |
| All results | Three `u64` values for sequence, action revision and result revision. Only `APPLIED` carries nonzero revisions. |
| `SNAPSHOT` extension | `u32` frame length, `u32` target count, one complete [VFOB snapshot](observation_wire.md) and one `u64` per unique permitted button. |

Action names match `[A-Za-z_][A-Za-z0-9_]*` within 64 bytes. The UTF-8
argument is bounded to 256 bytes at the codec layer. A click request is
49 bytes and its receipt is 32 bytes before pipe framing. Malformed frames
are rejected before dispatch. Codec failures preserve the caller's output.

[Wire tests](../../source/observation/test/interaction_wire.cpp) exercise
limits and separation. [Window tests](../../source/main_windows/test/interaction.cpp)
cover callbacks, permissions, races and shutdown.
