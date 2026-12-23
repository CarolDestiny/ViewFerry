# Menu contract

`ViewFerry::Menu` is a control whose entries are identified by stable string
IDs. Entry state is changed through the owning UI thread, and `activate()` uses
the same serialized path as other control requests.

`on_action()` runs on the owning UI thread after a command entry has passed the
enabled check. A separator cannot be activated. A submenu entry records an
action for the parent menu, while submenu presentation is a later composition
step.

The `AGENT` action source is reserved for authorized action requests that have
already passed the host's session policy. Menu code does not perform transport,
authentication, or permission checks.

The first implementation must preserve the following behavior.

- Item IDs are unique within one menu.
- Replacing items preserves no stale checked or enabled state.
- Failed updates preserve the previous item vector.
- Disabled commands return `INVALID_STATE` and do not call `on_action()`.
- Activation, observation publication, and the callback are ordered on the
  owning UI thread.
- A callback may update the menu. Requests routed through a closing owner are
  rejected, while detached operations follow the normal Control semantics.

Required tests cover item validation, state updates, activation sources,
callback ordering, detached behavior, and shutdown races. The public header is
backend-independent and remains C++11 compatible.
