# R2 rendering audit

**English** · [简体中文](zh/r2_rendering.md)

## Scope

R2 tightens the Win32 + Direct2D paint seam after the R1 frame-pacing audit.
The measurements are local Windows verification records and are not a
hardware-independent frame-rate benchmark.

- Host: Windows `10.0.26300.0`
- Build: CMake `4.4.2`, Ninja `1.13.2`
- Configurations: Debug and Release
- Acceptance gate: 79/79 tests in both configurations

## Changes

- A child HWND now initializes its D2D target once, clears the invalidated
  rectangle on later frames, and clips the native renderer to that rectangle.
  The fallback `DrawingContext` path uses the same target clip when it presents
  its CPU surface.
- The previous implementation called `ID2D1HwndRenderTarget::Resize()` on
  every paint, even when the client size was unchanged. R2 compares the target
  pixel size first, so unchanged frames avoid that resize call. A real resize
  resets the target generation and dependent resources.
- Solid-color brushes are cached per D2D target. DirectWrite text formats are
  cached per control instance. Image controls retain their D2D bitmap until the
  image data or target generation changes.
- `WM_DPICHANGED` invalidates target resources and re-applies existing layout
  constraints without silently changing the public coordinate policy.
- `control.lifecycle` now uses a native paint probe. It verifies that an 8x8
  invalidation changes pixels inside the rectangle while leaving a pixel at
  `(40,20)` unchanged, then sends a DPI notification and verifies that the
  target can be recreated and painted again.

## Performance interpretation

The previous low-frame-rate symptom had two independent sources. The examples
could update only at 12.5 Hz or 22 Hz, and the renderer performed avoidable
whole-target work on each invalidation. R1 corrected the example cadence and
interactive presentation. R2 removes the repeated same-size resize, limits
native drawing to the dirty region, and bounds common resource creation by
target or control lifetime.

This round does not claim a final frame-rate ceiling. Each control still owns
an independent HWND target, and full custom CPU drawing still builds a complete
surface before presentation. ETW or PresentMon traces remain a later hardware
validation step.
