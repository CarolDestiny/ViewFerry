# R1 rendering audit

**English** · [简体中文](zh/r1_rendering.md)

## Scope

This note records the first runtime audit of the Win32 + Direct2D presenter.
It is a local diagnostic record, not a hardware-independent benchmark.

- Host: Windows `10.0.26300.0`
- Build: CMake `4.4.2`, Ninja `1.13.2`
- Configurations: Debug and Release
- Acceptance gate: 79/79 tests in both configurations

## Findings

The settings/download example used an 80 ms worker delay between progress
updates. That puts the logical update cadence at about 12.5 Hz before the
renderer is involved. The worker also uses synchronous control writes, so this
cadence is visible as the progress animation cadence. The settings/download
and control gallery examples now use a 16 ms delay and one-percent increments.

The Win32 presenter had two avoidable resize costs. It requested a GDI erase and
invalidated every descendant after every top-level `WM_SIZE`. Child windows now
handle their own `WM_SIZE` invalidation, while the parent paints uncovered
pixels in `WM_PAINT` and avoids the extra erase. A final descendant repaint is
kept after `WM_EXITSIZEMOVE` so targets created for the interactive loop return
to normal presentation.

During the native move or size modal loop, child Direct2D HWND targets use
`D2D1_PRESENT_OPTIONS_IMMEDIATELY`. This is scoped to the loop and is restored
after it. It prevents a sequence of child targets from serially waiting for
normal presentation during the interaction.

## Remaining performance work

This change does not claim a final frame-rate ceiling. Each control still owns
an independent HWND render target, and several built-in controls create brushes
or DirectWrite objects during a paint. R2 will measure those costs separately,
add safe resource caching, and cover device-loss and DPI transitions. The CPU
`DrawingContext` path remains a deterministic test and fallback path rather
than the Win32 default-style path.
