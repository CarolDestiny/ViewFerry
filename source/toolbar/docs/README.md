# Toolbar

`ViewFerry::Toolbar` manages borrowed controls arranged by application-provided
layout constraints. Items may be registered before the toolbar is attached.
The toolbar attaches them on its owning window thread and releases them without
deleting application objects. Tab traversal skips the toolbar container and
visits its eligible child controls.

With the Linux X11 backend enabled, Cairo draws the toolbar surface and its
bottom border using the window theme.

```cpp
view_ferry::Toolbar toolbar;
view_ferry::Button save;
view_ferry::LayoutConstraints constraints;
constraints.left = view_ferry::layout_pixels(8.0f);
constraints.top = view_ferry::layout_pixels(4.0f);
constraints.width = view_ferry::layout_pixels(96.0f);
constraints.height = view_ferry::layout_pixels(28.0f);
toolbar.add_item(save, constraints);
```

`relayout()` reapplies each item's constraints. The observation type is
`toolbar`, and `item_count` is published after attachment and item removal.

Changes to toolbar size or window theme reapply item constraints.
Use `layout_content()` to size a measured item or add a Panel to arrange a
row of buttons.
