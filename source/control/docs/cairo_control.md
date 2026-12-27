# CairoControl

**English** · [简体中文](zh/cairo_control.md)

Use [`CairoControl`](../include/view_ferry/cairo_control.hpp) for custom drawing
on the Linux X11 backend. The [Gallery chart](../../../examples/gallery_chart.hpp)
draws the same samples with Cairo on X11 and [Direct2D](d2d1_control.md) on
Windows. For portable drawing, implement [`Control::on_draw`](README.md#callbacks).

| CMake target | Availability | Header |
| --- | --- | --- |
| `ViewFerry::control` | `VIEW_FERRY_HAS_CAIRO` | `<view_ferry/cairo_control.hpp>` |

Link the target to obtain the Cairo headers and libraries. The feature macro
comes from the selected SDK. The Windows and portable builds omit the type.

```cpp
#include <view_ferry/cairo_control.hpp>

class Marker final : public view_ferry::CairoControl {
    view_ferry::ErrorCode on_draw_cairo(
        const view_ferry::CairoDrawEvent& event) noexcept override {
        cairo_set_source_rgb(event.context, 0.1, 0.35, 0.8);
        cairo_rectangle(event.context, 0, 0, event.size.width, 3);
        cairo_fill(event.context);
        return view_ferry::ErrorCode::SUCCESS;
    }
};
```

## Drawing contract

- `on_draw_cairo` runs on the owning UI thread. Use the borrowed `context`
  only during this callback. ViewFerry manages its lifetime.
- `size` covers the full control and `theme` is a frame snapshot. Local
  coordinates stay fixed while a ScrollView exposes different parts of the
  control. The [Cairo subsurface](https://www.cairographics.org/manual/cairo-cairo-surface-t.html#cairo-surface-create-for-rectangle)
  is bounded by the window and ancestor clips. It paints into the current
  frame without allocating a separate portable pixel buffer.
- Return an error code to notify `on_draw_error`. The backend also checks
  Cairo status. The next control receives an independent drawing context.
  [Regression coverage](../test/cairo_control.cpp) includes a clipped child,
  an invalid restore, a sibling repaint and reattachment.
- Built-in controls continue to use their own native painters. Derive a new
  control to replace the appearance or interaction model.
