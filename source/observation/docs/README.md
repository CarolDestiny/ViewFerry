# Observation API

**English** · [简体中文](zh/README.md)

`view_ferry::ObservationHost` is a platform-independent in-memory source of window state. `view_ferry::ObservationReplica` applies a snapshot and consecutive changes without invoking application callbacks.

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/observation.hpp>`](../include/view_ferry/observation.hpp) | `view_ferry` | [`ViewFerry::observation`](../CMakeLists.txt) |

## Model

An attachment receives a host-assigned `ObservationIdentity`. `OBSERVATION_ROOT` identifies the top-level parent. The host increments `ObservationRevision` for every accepted addition, removal, property change, or action record.

`ObservationSnapshot` contains the complete control list at one revision. `ObservationChange` describes one committed change. An action record is separate from the property changes that an application may produce after the action.

`ObservationReplica::apply_snapshot()` replaces its local state and accepts the next revision after the snapshot. `apply_change()` accepts the next consecutive revision. A repeated older revision is ignored. A gap, unknown target, duplicate identity, or invalid parent returns `INVALID_STATE` and leaves the replica unchanged.

`ObservationHost::changes_since(after, result)` copies retained changes in revision order. It rejects a value greater than the current revision. The host keeps this history in memory for its own lifetime so a caller can establish a snapshot and then read the changes after that revision.

The module stores logical identities and values only. It does not store pointers, HWND values, device resources, or callbacks. It is an in-memory model and does not select a wire encoding or transport.

## Errors and ownership

All operations are `noexcept` and return `ErrorCode`. Allocation failures return `OUT_OF_MEMORY`. The caller owns result objects and can reuse them after a successful call. A failed snapshot operation leaves its output unchanged.

## Verification

[`test/model.cpp`](../test/model.cpp) covers attachment identity, tree snapshots, property and action changes, removal, consecutive revision checks, duplicate revision handling, and snapshot recovery after a gap.
