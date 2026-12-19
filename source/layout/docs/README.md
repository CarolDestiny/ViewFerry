# Layout API

**English** · [简体中文](zh/README.md)

`view_ferry::layout_resolve()` is the first platform-independent layout
contract. It converts a parent rectangle and six axis rules into one child
rectangle without creating windows or touching a renderer.

## Rules

`layout_pixels(value)` expresses pixels. `layout_percent(value)` expresses a
percentage of the parent axis and accepts values from 0 through 100.
`layout_stretch()` and `layout_auto()` fill the space left by the optional
start and end anchors. A fixed or percentage size takes precedence over the
anchors. When only an end anchor is present, a fixed-size child is placed from
the end of the parent. When neither anchor is present, it starts at the parent
edge.

All six values default to `layout_auto()`. Therefore an empty constraint set
fills the parent rectangle. A fill rule whose two margins exceed the parent
axis is rejected with `INVALID_ARGUMENT`. Failed calls leave the output
rectangle unchanged. The resolver rounds fractional pixels with the C++
standard-library nearest-integer rule.

The module is independent from Win32, Direct2D, controls, and threads. A later
window integration can resolve a layout on its owning UI thread and then call
the existing control geometry API.

## Verification

[`test/resolve.cpp`](../test/resolve.cpp) covers pixel and percentage sizes,
stretching, end anchoring, invalid percentages, negative dimensions, overflow
of fill margins, non-finite values, and output preservation on failure.
