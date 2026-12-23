# Composition controls design

This note records the API seams required before implementing `Panel` and `ScrollView`.
It is based on the current borrowed attachment model in `Control` and `MainWindows`.

The first implementation is now available in `source/panel` and
`source/scroll_view`. The notes below remain the contract and acceptance basis
for extending those controls with traversal, scroll bars, and richer child
composition.

## Current capabilities

- `MainWindows::attach(control, parent)` creates a native child window under an
  already attached parent control.
- `MainWindows::detach(control)` rejects detaching a control while it still has
  attached children.
- Geometry requests are synchronous from the caller perspective and are routed
  through the owning window thread.
- Layout constraints are currently stored by `MainWindows` and resolved against
  a native parent client rectangle.
- Native child windows are clipped by their parent window. A negative child
  position can represent a scrolled content offset.
- Focus is delegated to Win32 child-window focus and callbacks stay on the
  owning UI thread.

These capabilities are enough to construct a small nested tree from application
code. They do not yet give a composite control a safe way to manage its own
children.

## API gaps

### Child management

A `Control` cannot currently query its parent, enumerate children, or request a
child attachment from inside a derived composite control. The owner pointer is
private to the control backend, and `MainWindows` keeps the attachment registry
private. A `Panel` therefore cannot implement `add_child()` while preserving the
existing synchronous and cross-thread rules.

The first composition increment needs a protected child-management seam with
these properties:

- only an attached composite can add or remove a child
- the operation is routed to the composite's owning `MainWindows` thread
- application objects remain borrowed and keep their existing lifetime
  responsibility
- a child cannot be attached to two parents
- removing a child invalidates queued requests from its old attachment
- removing a parent with children remains an error

The public `Control` contract should also expose a parent query only if a stable
borrowed identity can be returned without leaking a backend pointer. Returning
an observation identity is a better fit for remote replay than returning a raw
`Control*`.

### Layout ownership

`MainWindows::set_layout()` associates one constraint set with each attachment.
A composite needs either a public way to set constraints for its registered
children or a documented rule that application code owns all child layout calls.
The latter does not meet the proposed `Panel` API, because the panel cannot
reflow its children after its own size changes.

The first implementation can reuse `LayoutConstraints` and add a panel-local
child record containing a borrowed child reference and its constraints. A
single owner-thread relayout pass should apply records in insertion order. A
later layout extension can add minimum and maximum sizes after the basic tree
seam is tested.

### Scroll state

`ScrollView` needs a viewport size, content extent, and two-dimensional offset.
The current geometry API can move a content child to a negative position, but it
cannot express a clamped scroll range or publish scroll state. The first public
scroll contract should therefore define:

```cpp
ErrorCode set_content(Control& content) noexcept;
ErrorCode clear_content() noexcept;
ErrorCode set_content_size(const ControlSize& size) noexcept;
ErrorCode content_size(ControlSize& result) const noexcept;
ErrorCode set_scroll_offset(const ControlPosition& offset) noexcept;
ErrorCode scroll_offset(ControlPosition& result) const noexcept;
```

The offset is clamped to `[0, content_size - viewport_size]` per axis. The
content control is positioned at the negative clamped offset. Scroll bars and
wheel input can follow after this contract is exercised.

### Focus boundaries

The current focus API reports native focus for one control. It does not define
tab order or whether a composite participates in traversal. `Panel` should be
non-focusable by default and delegate keyboard focus to its descendants.
`ScrollView` should retain focus on the currently focused descendant while a
scroll operation changes geometry. A later traversal API needs an explicit tab
index or traversal policy before composite controls can depend on it.

### Batch and shutdown behavior

A composite operation can queue several child geometry changes. The existing
synchronous request path can interleave application calls between those
requests. The composite seam needs one owner-thread operation that updates its
registry, applies layout or scroll geometry, and then invalidates affected
children. Detaching the parent or closing the window must reject new composite
operations and detach children without leaving a stale registry entry.

## Proposed implementation order

1. Add focused tests for parent queries, borrowed child registration, removal,
   stale requests after removal, and parent shutdown.
2. Add the protected child-management seam to `Control` and implement it in the
   Win32 backend without exposing HWND or `MainWindows` pointers publicly.
3. Implement `Panel` with borrowed child records and `LayoutConstraints`.
4. Implement `ScrollView` with one borrowed content child, clamped offsets,
   viewport clipping, and observation properties for content size and offset.
5. Add focus and shutdown tests before adding scroll bars or wheel gestures.

`Panel` and `ScrollView` should not be added to the public module index until
steps 1 and 2 have a stable contract. This keeps current controls compatible
while making the ownership and thread boundary explicit.
