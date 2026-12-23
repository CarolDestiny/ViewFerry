# Panel

`ViewFerry::Panel` is the first composition control. It manages borrowed child
controls and applies `LayoutConstraints` on the owning window thread.

The public contract is prepared while the child-management seam is being added
to `Control` and `MainWindows`. The module is not registered in the source build
until that seam has a tested implementation.

```cpp
view_ferry::Panel panel;
view_ferry::Label title;
view_ferry::LayoutConstraints constraints;
constraints.left = view_ferry::layout_pixels(12.0f);
constraints.top = view_ferry::layout_pixels(12.0f);
constraints.width = view_ferry::layout_pixels(240.0f);
constraints.height = view_ferry::layout_pixels(32.0f);
panel.add_child(title, constraints);
```

## Borrowed children

`Panel` does not delete children. The application keeps each child object alive
until `remove_child()` succeeds and the child is detached. A child can belong to
one parent at a time. Removing a child invalidates requests queued through the
old attachment generation.

The implementation must route add, remove, layout, and relayout through the
panel's owning UI thread. Calls made before attachment may record a pending
child record. The record is materialized after `on_observation_attached()`.

## Layout

Each child has one `LayoutConstraints` record. `relayout()` resolves every
record against the panel's current client size in insertion order. A failed
constraint leaves the affected child at its last valid geometry and returns the
first error.

## Focus and shutdown

A panel does not accept keyboard focus by default. Focus requests target a child
control. Removing a focused child clears focus before its native window is
destroyed. Closing the owning `MainWindows` invalidates new panel requests and
clears the panel registry after all child windows have detached.
