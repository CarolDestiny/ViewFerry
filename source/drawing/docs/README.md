# Drawing API

**English** · [简体中文](zh/README.md)

`view_ferry::DrawingContext` defines portable drawing operations. Backends may use different rasterizers or hardware acceleration. The current implementation uses an integer CPU rasterizer.

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/drawing.hpp>`](../include/view_ferry/drawing.hpp) | `view_ferry` | [`ViewFerry::drawing`](../CMakeLists.txt) |

## Cross-platform drawing consistency

Given the same surface dimensions, scale, initial contents, resources and commands, backends must preserve appearance. Geometry, text metrics, clipping and draw order must agree. Solid interiors and untouched areas match exactly. Only edges marked in each test scene allow bounded coverage differences. Global averages must not hide shifts, clipping leaks or color changes. Different backends need not emit identical bytes.

## CPU reference renderer

`DrawingSurface` stores tightly packed, top-down premultiplied BGRA8 pixels. It accepts at most 16,384 pixels per side and 16,777,216 pixels total. Allocation failure returns `OUT_OF_MEMORY` and preserves the previous surface. Inputs are straight-alpha 8-bit sRGB colors. Source-over compositing rounds each product separately using `(channel × alpha + 127) / 255` with integer division.

Lines use a canonicalized integer Bresenham path, including both endpoints. Rectangles and ellipses test pixel centers using integer arithmetic and include boundary pixels. Rounded corners use the same integer center test. A stroke is the outer shape minus the same shape inset by the stroke width on each side; rectangle and ellipse strokes use this same rule. Clipping intersects the requested clip with surface bounds. Invalid inputs return `INVALID_ARGUMENT` without changing pixels.

Text intentionally does not use host fonts. The caller supplies a tightly packed 8-bit coverage-mask atlas in Unicode scalar-value order, plus a fixed cell size and first code point. There is no shaping, fallback, kerning, or implicit line breaking. The exact same atlas bytes must be supplied on each platform. The caller keeps the borrowed atlas alive for each call.

## DrawingContext

A context is created by `DrawingSurface` or supplied to `Control::on_draw()`. It cannot be copied or constructed by applications. A control's context is valid only for the duration of that callback, on its owner UI thread. Drawing calls execute immediately in order; they do not enqueue separate window messages.

`bounds()` returns the full local surface bounds regardless of clipping. `Rect` is `{x, y, width, height}` and `Color` is `{r, g, b, a}`, with channels in 0–255.

```cpp
Rect bounds() const noexcept;
ErrorCode fill_rect(Rect rect, Color color) noexcept;
ErrorCode draw_rect(Rect rect, Color color, int width = 1) noexcept;
ErrorCode fill_rounded_rect(Rect rect, int radius, Color color) noexcept;
ErrorCode draw_rounded_rect(Rect rect, int radius, Color color,
                            int width = 1) noexcept;
ErrorCode fill_ellipse(Rect rect, Color color) noexcept;
ErrorCode draw_ellipse(Rect rect, Color color, int width = 1) noexcept;
ErrorCode draw_line(Point start, Point end, Color color) noexcept;
ErrorCode set_clip(Rect rect) noexcept;
ErrorCode measure_text(const std::u32string& text, const BitmapFont& font,
                       Size& result) const noexcept;
ErrorCode draw_text(Point origin, const std::u32string& text,
                    const BitmapFont& font, Color color) noexcept;
```

All geometry and radii are integer pixels. Rectangle sizes must be positive. Stroke width must be positive and no more than half the smaller dimension. Rounded-rectangle radius must be between zero and half the smaller dimension; a stroked rounded rectangle requires the radius not exceed the stroke width. `set_clip()` replaces the current clip; it does not push a clip stack. Empty intersections are valid and draw no pixels.

`DrawingSurface::reset()` clears the surface to the requested color and resets clipping to the full bounds. Same-size resets reuse allocated storage. The `pixels()` pointer is borrowed and is invalidated by a size-changing reset or surface destruction.

## Custom control example

Derive from [Control](../../control/docs/README.md) and use `event.context` in the owner UI thread callback. `event.origin` and `event.size` describe the dirty rectangle, not the full control bounds. Call `invalidate()` after attachment to request a repaint. Requesting another frame in the callback does not cancel the current one.

```cpp
#include <view_ferry/control.hpp>

class Badge final : public view_ferry::Control {
protected:
    void on_draw(const view_ferry::ControlDrawEvent& event) noexcept override {
        auto& ctx = event.context;
        const auto box = ctx.bounds();
        const int radius = box.width >= 16 && box.height >= 16 ? 8 : 0;
        const auto result =
            ctx.fill_rounded_rect(box, radius, {36, 100, 220, 255});
        if (result != view_ferry::ErrorCode::SUCCESS) {
            on_draw_error(result);
        }
    }
};
```

## Visual acceptance

See the [visual acceptance page](visual_acceptance.md) for the scene contract,
CTest labels, and the separation between reference bytes and native
presentation.

## Verification

The [visual tests](../test/visual.cpp) check rounded corners, clipping, layering and bitmap text. For a red radius-2 corner over transparent black, marked outer samples allow alpha 0–96 and inner samples 223–255. Glyph samples with mask 128 allow 127–129. Premultiplied red must equal alpha, with blue and green zero. These ranges apply only to their fixtures, not to the entire image.

The [reference pixel tests](../test/pixels.cpp) check exact bytes only for the CPU reference renderer. The [matrix](../../../.github/workflows/drawing.yml) runs both suites separately in Debug and Release on Linux, Windows and macOS, with a separate native presentation check on Windows. New backends should run the same visual scenes without having to reproduce CPU rounding.
