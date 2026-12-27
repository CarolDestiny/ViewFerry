# RadioButton

**English** · [简体中文](zh/README.md)

`view_ferry::RadioButton` exposes label text and checked state through
synchronous, thread-safe requests. Click the control or press Space or Enter
while focused to select it. The arrow keys move focus and selection within an
attached group, skipping hidden and disabled members.

Assign a shared UTF-8 ID with `set_group(id)` and read it with `group(out)`.
An empty ID gives the control independent selection. On Windows and Linux
X11, attached controls with the same ID and direct parent form one group. Selecting one
member clears the previous selection. Attaching an already checked member or
moving a checked member into a group also selects it. Explicitly clearing the
selection is allowed. Detaching preserves the group's ID and the member's
last checked value.

The observation type is `radio_button`. Attached controls publish `text` and
`checked` properties, including when another member clears a selection.

Override the protected `on_selected() noexcept` to handle a new selection
from a click, Space, Enter, or group navigation with an arrow key. Only the
newly selected control gets the callback. It runs on the owning UI thread
after the previous selection is cleared and the checked observations for the
affected members are updated. The callback can read and write those states
through the public API. Selecting an already checked control leaves the
observation revision unchanged. Programmatic writes, initialization and group
changes skip the callback, including updates from a model or a remote replica.

The [X11 interaction test](../test/x11_interaction.cpp) covers mouse and
keyboard selection, group isolation, skipped members and native rendering.
