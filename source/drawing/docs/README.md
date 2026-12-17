# Drawing API

**English** · [简体中文](zh/README.md)

`view_ferry::DrawingContext` provides a platform-independent integer rasterizer. Every backend uses the same implementation; platform code only presents its finished pixel buffer.

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/drawing.hpp>`](../include/view_ferry/drawing.hpp) | `view_ferry` | [`ViewFerry::drawing`](../CMakeLists.txt) |

## Pixel contract

For a given initial surface and sequence of drawing calls, the top-down, tightly packed BGRA8 premultiplied pixel buffer is the output. Every byte, including alpha and untouched pixels, must match exactly on every platform. No tolerance, platform-specific rasterizer, floating-point geometry, system font fallback, color-profile conversion, scaling, or antialiasing is permitted in this contract. This applies to the output of `DrawingSurface`; a native window presenter must preserve the buffer bytes and must not feed pixels through another rasterizer. The operating system compositor and physical display are downstream and are not covered.

`DrawingSurface` rejects dimensions above 16,384 per side or 16,777,216 total pixels. Allocation failure returns `OUT_OF_MEMORY` and preserves the previous surface. Coordinates use integer pixels. Colors use straight-alpha sRGB-encoded 8-bit channels; source-over composition rounds each premultiplication to nearest with ties upward. The stored bytes are premultiplied BGRA8.

Lines use a canonicalized integer Bresenham path, including both endpoints. Rectangles and ellipses test pixel centers using integer arithmetic and include boundary pixels. Rounded corners use the same integer center test. A stroke is the outer shape minus the same shape inset by the stroke width on each side; rectangle and ellipse strokes use this same rule. Clipping intersects the requested clip with surface bounds. Invalid inputs return `INVALID_ARGUMENT` without changing pixels.

Text intentionally does not use host fonts. The caller supplies a tightly packed 8-bit coverage-mask atlas in Unicode scalar-value order, plus a fixed cell size and first code point. There is no shaping, fallback, kerning, or implicit line breaking. The exact same atlas bytes must be supplied on each platform. The caller keeps the borrowed atlas alive for each call.

## DrawingContext

A context is created by `DrawingSurface` or supplied to `Control::on_draw()`. It cannot be copied or constructed by applications. A control's context is valid only for the duration of that callback, on its owner UI thread. Drawing calls execute immediately in order; they do not enqueue separate window messages.

```cpp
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

All geometry and radii are integer pixels. Rectangle sizes must be positive. Stroke width must be positive and no more than half either dimension. Rounded-rectangle radius must be between zero and half the smaller dimension. `set_clip()` replaces the current clip; it does not push a clip stack. Empty intersections are valid and draw no pixels.

`DrawingSurface::reset()` clears the surface to the requested color and resets clipping to the full bounds. Same-size resets reuse allocated storage. The `pixels()` pointer is borrowed and is invalidated by a size-changing reset or surface destruction.

## Verification

[`test/pixels.cpp`](../test/pixels.cpp) compares every output byte against checked-in expected pixels and exact channel values. The [`drawing workflow`](../../../.github/workflows/drawing.yml) runs the same suite in Debug and Release on Linux, Windows, and macOS. These tests verify the shared rasterizer; each future platform presenter also needs a readback test proving it transfers those bytes without conversion.
