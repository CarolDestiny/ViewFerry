# Panel

**English** · [简体中文](zh/README.md)

## Overview

`view_ferry::Panel` groups a set of child controls and lays them out in a
constraint pane, row, column, or grid. The public types are in
[panel.hpp](../include/view_ferry/panel.hpp). Link `ViewFerry::panel`.

## API index

| API | Purpose |
| --- | --- |
| [set_flow_layout](#flow-options) | Selects the layout mode, padding, gap, and responsive breakpoint |
| [add_child and remove_child](#child-registration) | Registers and releases a borrowed child |
| [set_child_layout and clear_child_layout](#child-layout) | Updates or releases a child's geometry rules |
| [child_count and relayout](#queries-and-invalidation) | Reads registrations or reapplies layout |

## Usage notes

A panel borrows its children. Keep every registered child alive until its
registration is removed or the owning panel is detached and its registrations
cleared. Before runtime destruction, detach the native controls or close the
owning window. A pending child can be registered in one panel at a time and
nested panels must be acyclic. Use `Panel` to manage the registered child's
attachment, position, and size.

Operations follow the control's thread routing. Before attachment, mutations
record configuration and `measure` can read it from an application thread.
After attachment, requests run on the owning window thread. Reentrant requests
to mutate the same panel during a layout pass return `INVALID_STATE`.
Operations can also report shutdown errors from the owning window. A panel
does not receive keyboard focus by default.

With the Linux X11 backend enabled, nested panels use the same sizing rules
and allow Tab to reach eligible descendants. Cairo fills a plain panel with
the themed background before drawing its children.

On Windows a plain `Panel` uses its Win32 paint DC to fill the damaged region
with the theme background. Child windows keep their own painters. Derived
panels can still customize appearance through
[`Control::on_draw()`](../../control/docs/README.md#callbacks). A plain panel
stores the error flag from `set_error()` without drawing an outline.

## API reference

### Flow options

```cpp
ErrorCode set_flow_layout(const PanelFlowLayout& layout) noexcept;
```

`PanelFlowLayout::mode` is `CONSTRAINTS` by default. `padding` is an inset
for the entire panel. `gap` spaces adjacent flow cells, defaults to `-1`
for theme spacing, and may be set to any nonnegative value. `columns` is
a positive Grid column limit, with a default of two. `collapse_below`
defaults to zero. A Row or Grid becomes a Column when the panel width is
below a positive breakpoint.

- **Constraints** resolves each child relative to the padded panel. It uses
  the [anchor and size resolver](../../layout/docs/README.md) and measures
  content dimensions when requested.
- **Row** allocates width in insertion order on a horizontal axis. Automatic
  widths use preferred content sizes. Stretch widths share the remaining
  room by weight, with remaining room redistributed when a track reaches its
  maximum.
- **Column** stacks measured heights vertically and automatic widths can fill
  the padded breadth. Stretch heights share space beyond the children's
  preferred heights.
- **Grid** fills rows in insertion order with equal available column widths,
  differing by at most one unit. Each row sizes to its tallest child.
  Alignment controls how narrower or shorter children are placed in the cell.

The flow modes apply margin, dimensions, minimum and maximum sizes, and
alignment. Anchors apply in constraint mode. On the horizontal axis, cells
can become smaller than a child's requested minimum when space runs out.
Rows and grids can use a breakpoint to avoid narrow cells. A Column or Grid
can extend vertically beyond the panel. For overflow, use
[ScrollView](../../scroll_view/docs/README.md) with measured content. Hidden
children retain their space. An empty cell is placed outside the parent's
visible region and retains the child's visibility setting.

`INVALID_ARGUMENT` means an invalid mode, padding, gap, column limit,
or breakpoint. A successful call configures the mode and, if attached,
updates its children before returning.

### Child registration

```cpp
ErrorCode add_child(Control& child,
                    const LayoutConstraints& constraints = LayoutConstraints()) noexcept;
ErrorCode remove_child(Control& child) noexcept;
```

`add_child` accepts a detached, unregistered child with valid constraints.
An attached panel attaches it and arranges the flow immediately. A detached
panel attaches its registrations when the panel enters the window's tree.
An invalid constraint or cycle returns `INVALID_ARGUMENT`. A duplicate,
already attached child, or missing registration returns `INVALID_STATE`.
Allocation failures return `OUT_OF_MEMORY`.

`remove_child` detaches a registered child and relayouts the remainder. If
detachment succeeds and the ensuing relayout fails, the child remains detached.
A reset of a layout rule does not remove a registration.

### Child layout

```cpp
ErrorCode set_child_layout(Control& child,
                           const LayoutConstraints& constraints) noexcept;
ErrorCode clear_child_layout(Control& child) noexcept;
```

`set_child_layout` replaces the rules with a valid rule set, restoring the
child to the flow if necessary. `clear_child_layout` removes the child from
automatic layout and leaves its current native geometry for the caller to
manage. Both require a registered child.

### Queries and invalidation

```cpp
ErrorCode child_count(std::size_t& result) const noexcept;
ErrorCode relayout() noexcept;
```

`child_count` includes pending and manually positioned children. It writes
the result only on success. `relayout` applies the current configuration to
attached children and succeeds without changing a detached panel. Native size
changes and scheduled content or theme updates also trigger layout. Inherited
`measure(available_width, result)` reports preferred size for a positive
available width, using the same Row widths and Grid tracks as arrangement.
It leaves the result unchanged on error.

## Example

```cpp
#include <view_ferry/label.hpp>
#include <view_ferry/panel.hpp>

int main() {
    view_ferry::Label title;
    view_ferry::Label details;
    view_ferry::Panel card;
    view_ferry::PanelFlowLayout layout;
    layout.mode = view_ferry::PanelLayoutMode::GRID;
    layout.columns = 2;
    layout.collapse_below = 480;
    layout.padding = {12, 12, 12, 12};

    using view_ferry::ErrorCode;
    if (card.set_flow_layout(layout) != ErrorCode::SUCCESS ||
        card.add_child(title) != ErrorCode::SUCCESS ||
        card.add_child(details) != ErrorCode::SUCCESS) {
        return 1;
    }
    view_ferry::ControlSize measured;
    return card.measure(320, measured) == ErrorCode::SUCCESS ? 0 : 1;
}
```

At width 320, the panel measures the two labels in a single column. The panel's
attached layout uses the same breakpoint. See [responsive tests](../test/responsive.cpp).
