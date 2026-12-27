# ListView

**English** · [简体中文](zh/README.md)

`view_ferry::ListView` presents an [ItemModel](../../model/docs/README.md).
Bind a borrowed model with `set_model(&model)`. Keep it alive while it is
bound. After a successful replacement or `set_model(nullptr)` returns, the
list no longer uses the previous model. Detaching the list or closing its
window preserves the binding. Complete detachment before destroying the list.

## Updates and threading

- Model writers can run on background threads. Their notifications schedule a
  refresh on the owning UI thread and return without waiting for it. Several
  revisions can share a refresh. The model keeps the full change history
  available through `ItemModel::changes_since()`.
- A queued refresh reads the model currently bound to the list. Replacing a
  model clears selection and ends its old subscription. On X11, detachment
  invalidates queued notifications from that attachment. Updates while detached
  are read on the next synchronized list call or when attaching again.
- `item_count()`, `current_index()`, `selected_item()`, `selection()`, and
  `model_revision()` synchronize pending changes before reading the snapshot.
  `refresh()` forces a reread. These calls use the window thread when attached
  and serialize operations when detached. Built-in models copy the rows and
  revision under one lock. A custom model using the fallback snapshot under
  heavy writes can return `INVALID_STATE`. The previous snapshot is retained
  and the next refresh can retry.
- `model_revision()` reports the displayed snapshot revision, or zero without
  a model. Attached lists publish `item_count`, `current_index` and
  `model_revision` as observation properties, including while hidden.

## Selection

`set_current_index()` selects an enabled item or clears the selection with
`NO_SELECTION`. A disabled or out-of-range index returns `INVALID_ARGUMENT`.

`set_current_key(const std::string& key)` refreshes, finds the key, and selects
its row in one request. The key must be nonempty and identify exactly one
enabled item. An empty, duplicate, disabled, or missing key returns
`INVALID_ARGUMENT` without making a selection change. The refresh can still
preserve, move, or clear the previous selection as the model changes.

`selection(ListSelection& result) const noexcept` copies the index, complete
item, and revision from one synchronized model snapshot. Its `index`, `item`,
and `revision` describe the captured selection even if the model changes
again before the caller uses it. Without a selection, `selection()` and
`selected_item()` return `INVALID_STATE`. A failed `selection()` leaves the
output unchanged.

Use stable, unique, nonempty item keys to preserve selection when rows move.
Removing or disabling the selected item clears its selection. An empty key
uses the current index as long as that index still contains an enabled item
with an empty key. Replacing the model clears selection.

Click an enabled row to select it. Up and Down move through enabled rows and
Home and End select the first or last enabled row. Keyboard navigation keeps
the selection visible.

On Windows and Linux X11, pressing F2 with a selected row on the focused
list calls `on_edit_requested()`. Override this hook to open your own editor.
Read `selection()` in the callback and use its revision when saving.
The [Gallery](../../../examples/gallery_list.hpp) sends F2 and the Rename
menu command through the same editor. Rebuild derived controls when
updating the library because this hook extends the virtual interface.

Override `on_selection_changed(index)` to react to a new selection,
including an item that moved to another index or a cleared selection
(`NO_SELECTION`). An update to the selected item's text alone leaves the
index unchanged. The callback runs on the owning window thread when attached
and on the invoking thread after the request unlocks the list when detached.
Detached callbacks can overlap when multiple callers use the list concurrently.
A refresh can trigger this callback. `selection()` captures its result before
the callback runs, so reentrant changes leave that result intact.

The mouse wheel scrolls the rows with the system wheel setting on Windows
and three rows per notch on X11. The selection stays in place while
browsing, including during model updates. At the top or bottom, further
wheel input in that direction can scroll an enclosing `ScrollView`.
Right-click and Shift+F10 route to the inherited `on_context_menu()` hook.

The preferred height is four rows and the preferred width is capped at 240
client units. A stretch layout can allocate more space. The previous allocation
does not force a tall list when the window narrows.

The Windows Direct2D renderer and the X11 Cairo/Pango renderer size rows
from the theme font and spacing. Pointer selection uses the same row height.
Text that exceeds the available width is shown with an ellipsis. The model
keeps the full text.

## Verification

The [selection tests](../test/selection.cpp) cover keyed selection, background
insertion and removal, model replacement, preserved outputs on failure, and
reentrant callbacks on detached and attached lists. The
[X11 interaction test](../test/x11_interaction.cpp) covers native rendering,
row scrolling, mouse and keyboard selection, F2, context requests and
window closure. The [X11 notification tests](../test/x11_notifications.cpp)
cover background writes during model replacement, detachment, reattachment
and window shutdown.
