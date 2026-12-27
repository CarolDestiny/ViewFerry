# Menu contract

**English** · [简体中文](zh/README.md)

`ViewFerry::Menu` is a control whose entries are identified by stable string
IDs. Entry state is changed through the owning UI thread, and `activate()` uses
the same serialized path as other control requests.

`on_action()` runs on the owning UI thread after a command entry has passed the
enabled check. A separator cannot be activated. A submenu entry records an
action for the parent menu. The application can use this action to present the
submenu.

On Win32 and Linux X11, click a row or focus the menu and use Up, Down, Home, and End to
choose an entry. Space and Enter activate the selected entry on release.
Selection skips unavailable entries and separators. A pointer press activates
only if it retains capture and ends on the original row. Focus loss, hide,
disable, or a replaced item list cancels a pending gesture. Size the vertical
menu for at least 30 client pixels per row. Larger theme fonts and spacing
increase the row height.

The `AGENT` action source is reserved for authorized action requests that have
already passed the host's session policy. Menu code does not perform transport,
authentication, or permission checks.

The first implementation must preserve the following behavior.

- Item IDs must be unique, nonempty UTF-8 strings without embedded NUL
  bytes. This keeps each callback ID identical to its observed action name.
- Replacing items preserves no stale checked or enabled state.
- Failed updates preserve the previous item vector.
- Disabled commands return `INVALID_STATE` and do not call `on_action()`.
- Activation, observation publication, and the callback are ordered on the
  owning UI thread.
- A callback may update the menu. Requests routed through a closing owner are
  rejected. Detached activation invokes the callback on the caller thread.

Required tests cover item validation, state updates, activation sources,
callback ordering, detached behavior, and shutdown races. The public header is
backend-independent and remains C++11 compatible.

Use the [ContextMenu](context_menu.md) API to open a native popup from an existing control.
