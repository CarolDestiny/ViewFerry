# Observation viewer

**English** · [简体中文](zh/README.md)

Include `<view_ferry/observation_view.hpp>` and link
`ViewFerry::observation_view` to render a filtered observation tree in a
dedicated viewer window. On Windows and Linux X11, the viewer creates native
ViewFerry controls with its default theme. Call `construct()` once, `apply()` with
the current replica snapshot, and `show()` when the window is ready.
A single caller owns and uses the viewer. `set_position(x, y)` chooses a
local position. `set_size(width, height)` and `size(width, height)` set and
read the client dimensions. The host can include these dimensions in a
snapshot offer. See the [viewer program](../../../examples/read_only/viewer.cpp)
and [public header](../include/view_ferry/observation_view.hpp).

`capabilities()` reports support for `label`, `progress_bar`, `button`,
and `check_box`. By default buttons and checkboxes have input disabled. An unknown
type appears as a label with its type name and preserves the attachment
tree. The viewer uses the observed control position, size, visibility,
and supported value properties. The top-level window has its own title
and initial size. Custom painting, source-window themes, and application
callbacks are outside the rendering contract.

`apply()` updates existing controls when their remote identity, type, and
parent remain stable. A change of source window or parent type replaces
the affected subtree. Missing fields use viewer defaults. For labels, the
viewer restores `title`, `heading`, `muted`, and `body`
from the `style` property using its local theme. Missing and unknown
style values resolve to the normal body style. A style-only change keeps
the label and its attached controls in place.
During a progress range transition that temporarily inverts the endpoints,
the viewer uses the default range until both endpoints are valid.

Use an [ObservationReplica](../../observation/docs/README.md) to manage
revision continuity and pass it the transport's filtered snapshots and
changes. The viewer accepts finished snapshots and does not use revision
numbers to order them. Invalid control trees are rejected before changing
the visible controls. If memory allocation fails, construction and snapshot
updates return `OUT_OF_MEMORY`. Once native updates begin, a failure can
leave a partial update. The caller can retry with a fresh snapshot.
`rendered_snapshot()` inspects the viewer's own state and returns viewer-local
identities.

On platforms without a native backend, `construct()` reports
`WINDOW_CREATION_FAILED`.

## Host-authorized button requests

Construct a viewer with `construct_interactive(handler)` and call
`apply_interactive(snapshot, click_targets)`. Use unique source button IDs
from the snapshot. A root, duplicate, missing or non-button ID returns
`INVALID_ARGUMENT`. A viewer built with `construct()` returns `INVALID_STATE`.
Supply grants on each apply. An empty list or `apply(snapshot)` restores
read-only behavior. Hidden or disabled buttons and buttons with hidden or
disabled ancestors cannot be activated. Replaying state never calls the handler.

`ObservationClickHandler::on_click` receives an `ObservationClick` on the
viewer's UI thread. Copy `window`, `revision` and `identity` from that event
and queue the request to a worker. The fields identify the last applied
source snapshot. Keep the handler alive through destruction of the viewer.
Delivery pauses during native updates. Recover from a failed update by
applying a fresh snapshot successfully before continuing.

The list controls local input only. The host checks the authenticated
principal, grants, target and revision on each request.
[Tests](../test/click.cpp) cover passive fallback, source changes,
disabled ancestors and local clicks.
