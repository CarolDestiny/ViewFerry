# Layout API

**English** · [简体中文](zh/README.md)

## Overview

`ViewFerry::layout` provides geometry rules through [layout.hpp](../include/view_ferry/layout.hpp) in the `view_ferry` namespace. The resolver has no dependency on Win32, controls, or rendering. [Panel](../../panel/docs/README.md) uses these rules for constraints and flow layout.

## API index

| API | Purpose |
| --- | --- |
| [LayoutValue](#values) | Represents an anchor or dimension rule |
| [LayoutConstraints](#constraints) | Holds rules for both axes, margins, limits, and alignment |
| [layout_validate](#validation-and-resolution) | Checks an independent rule set |
| [layout_resolve](#validation-and-resolution) | Resolves a child rectangle against a parent |

## Usage notes

Use the same integer units for the parent, margins, size limits, and output. Values may use fractional units and round to the nearest integer, with ties away from zero. The caller owns the inputs and output and can resolve different rectangles concurrently.

## API reference

### Values

| Function | Rule |
| --- | --- |
| `LayoutValue layout_auto() noexcept` | Leaves an anchor unset. In constraints, an automatic dimension fills its available span. |
| `LayoutValue layout_pixels(float value) noexcept` | Uses an explicit position or dimension. A position may be negative. |
| `LayoutValue layout_percent(float value) noexcept` | Uses 0 through 100 percent of the corresponding parent extent. |
| `LayoutValue layout_stretch() noexcept` | Fills the available span in the resolver and uses weight 1 in a flow container. |
| `LayoutValue layout_stretch(float weight) noexcept` | Distributes spare space in a flow container. Use a positive finite weight. Zero is interpreted as weight 1 for compatibility. |
| `LayoutValue layout_content() noexcept` | Uses the measured width or height supplied to the resolver. |

### Constraints

`LayoutConstraints` defaults to automatic anchors and dimensions, a zero
`LayoutInsets` margin, zero minimum dimensions, and `INT_MAX` maximum
dimensions. `min_width`, `min_height`, `max_width`, and `max_height` bound
the requested size after resolving it. A minimum may extend beyond the parent.
A container can apply its own clipping rules.

The margin is added to the corresponding anchor offset. An explicit anchor
on one edge pins that edge. With neither anchor or both anchors present,
`horizontal_alignment` and `vertical_alignment` can be `START`, `CENTER`,
`END`, or `STRETCH`. In the resolver, `STRETCH` aligns from the start of
the available span and leaves sizing to the dimension rule. A fixed-size child
with both anchors and default alignment starts at the left or top anchor.

`LayoutRect` holds an origin and size. `LayoutSize` holds the measured
dimensions independently of an origin.

### Validation and resolution

```cpp
ErrorCode layout_validate(const LayoutConstraints& constraints) noexcept;
ErrorCode layout_resolve(const LayoutRect& parent,
                         const LayoutConstraints& constraints,
                         LayoutRect& result) noexcept;
ErrorCode layout_resolve(const LayoutRect& parent,
                         const LayoutConstraints& constraints,
                         const LayoutSize& content,
                         LayoutRect& result) noexcept;
```

Validation returns `INVALID_ARGUMENT` for invalid kinds, out-of-range values,
non-finite inputs, negative margins or minima, and maxima smaller than minima.
Resolution also rejects negative extents and unrepresentable coordinates.
Failure leaves `result` unchanged.

The three-argument overload supplies zero for the content dimensions. It returns
`INVALID_ARGUMENT` for a fill span with a negative extent. The measured overload
accepts nonnegative `content` and starts at zero when the available fill span
is negative, before applying the minimum and maximum. Use it for containers
which may briefly have very small bounds during attachment or resizing.

## Example

```cpp
#include <view_ferry/layout.hpp>

int main() {
    view_ferry::LayoutConstraints rules;
    rules.right = view_ferry::layout_pixels(12);
    rules.width = view_ferry::layout_content();
    rules.max_width = 120;
    rules.margin.right = 4;

    view_ferry::LayoutRect result;
    const auto code = view_ferry::layout_resolve(
        {0, 0, 300, 48}, rules, {160, 22}, result);
    return code == view_ferry::ErrorCode::SUCCESS &&
                   result.x == 164 && result.width == 120 ? 0 : 1;
}
```

This right-aligns a measured 160-unit child, caps its width to 120 units,
and leaves 16 units to its right. See [layout tests](../test/resolve.cpp).
