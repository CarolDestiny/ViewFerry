# Visual acceptance

**English** · [简体中文](zh/visual_acceptance.md)

[Drawing API](README.md) · [Project roadmap](../../../docs/plan.md)

The drawing contract separates portable scene behavior from native
presentation. The repository has a CPU reference renderer, a Windows Direct2D
offscreen renderer, and a Win32 Direct2D presenter for HWND controls.

## Scene coverage

`drawing.visual` uses one deterministic scene and checks the following
observations.

- Rounded geometry has bounded coverage only at marked edge samples.
- Solid interiors and untouched pixels keep their expected colors and alpha.
- A clip rectangle limits a later blue layer without leaking outside it.
- Bitmap text uses the supplied atlas and reports the expected cell metrics.
- Premultiplied red keeps its color channels equal to the resulting alpha.

`drawing.reference_pixels` checks exact BGRA bytes for lines, rectangles,
ellipses, rounded rectangles, clipping, alpha blending, and bitmap text. Its
byte identity applies to the CPU reference renderer only.

`drawing.d2d1` runs the rounded geometry and clipping scene through an
independent `ID2D1DCRenderTarget`. It checks solid interior colors, untouched
transparent pixels, clipped blue coverage, bounded rounded-edge alpha, and a
DirectWrite text layout metric. The D2D scene uses the same dimensions and
logical geometry as `drawing.visual`, while allowing D2D-specific edge samples.

The tests are labeled so a new renderer can run the same scene without
weakening the reference regression.

```text
drawing                 Portable visual scene and reference checks
visual_consistency      Bounded-coverage scene
reference_renderer      Exact CPU byte regression
native_presenter        Win32 Direct2D control presentation
win32_d2d1              Win32 backend presentation
d2d1_renderer           Independent Direct2D offscreen scene
```

Run the available checks with CTest.

```powershell
ctest --test-dir build/debug -L drawing --output-on-failure
ctest --test-dir build/debug -L native_presenter --output-on-failure
```

The current matrix builds the drawing checks on Linux, Windows, and macOS in
Debug and Release. The Windows matrix runs the independent D2D1 scene in
addition to the CPU reference scene. Native HWND presentation remains a
separate check.
Adding another renderer requires running this scene and recording any
renderer-specific edge tolerance separately.
