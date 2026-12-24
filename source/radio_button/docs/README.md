# RadioButton

`view_ferry::RadioButton` exposes label text and checked state through
synchronous, thread-safe requests. Click the control or press Space or Enter
while focused to select it. The arrow keys move focus and selection within an
attached group, skipping hidden and disabled members.

Assign a shared UTF-8 ID with `set_group(id)` and read it with `group(out)`.
An empty ID gives the control independent selection. On Win32, controls with
the same ID and direct parent form one group while attached. Selecting one
member clears the previous selection. Attaching an already checked member or
moving a checked member into a group also selects it. Explicitly clearing the
selection is allowed. Detaching preserves the group's ID and the member's
last checked value.

The observation type is `radio_button`. Attached controls publish `text` and
`checked` properties, including when another member clears a selection.
