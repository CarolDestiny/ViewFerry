# R3 presentation and target recovery

**English** · [简体中文](zh/r3_presentation.md) · [Three runs](r3_presentation.csv)

**Keep the child HWNDs for now.** Batching the native rows reduced median
submission time in immediate mode from 1.224 to 0.439 ms. Median time through
the desktop flush changed from 5.635 to 5.854 ms. Normal presentation was
sensitive to the desktop refresh interval. These samples do not establish a
consistent improvement in visible responsiveness for a shared compositor.

## Reproduce

Windows 10.0.26300.0, MinGW-w64 GCC 16.2.0, CMake 4.4.2, Release. Run on an
interactive desktop. Timing is deliberately outside CTest.

```powershell
cmake --preset release
cmake --build --preset release --target vf_present_benchmark
1..3 | ForEach-Object { build\release\toolchain\vf_present_benchmark.exe }
ctest --preset release -R "control.render_recovery|control.lifecycle"
```

The [benchmark](../../toolchain/present_benchmark.cpp) paints four 360 × 24
progress rows at 50%. The independent case uses four child windows. The
batched case replays the same native ProgressBar painter with translations on
a single 360 × 96 target. The CPU case draws equivalent geometry using the
custom reference surface. This isolates rendering cost. It excludes input
routing, damage tracking and the cost of merging a real application tree.

Five warm-ups precede 60 full frames per case. Each column shows the median
of three run-level values. Percentiles use nearest rank. Times are in ms.
Submit covers the UI thread's render loop through the last `EndDraw`.
Flush includes a subsequent [DwmFlush](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmflush).
Thread CPU is kernel plus user time over elapsed time on one thread. Its
resolution is coarse for short runs.

| Path | Targets | Thread CPU | Submit p50 | Submit p95 | Flush p50 | Flush p95 |
|---|---:|---:|---:|---:|---:|---:|
| Native | 4 | 9.7% | 6.997 | 7.933 | 11.424 | 12.188 |
| Native | 1 | 4.7% | 6.383 | 7.061 | 11.709 | 12.190 |
| Native immediate | 4 | 17.3% | 1.224 | 1.881 | 5.635 | 6.444 |
| Native immediate | 1 | 8.6% | 0.439 | 0.864 | 5.854 | 6.381 |
| CPU | 4 | 30.5% | 1.726 | 7.457 | 5.836 | 11.843 |
| CPU | 1 | 11.5% | 0.800 | 6.195 | 5.969 | 11.927 |
| CPU immediate | 4 | 34.4% | 1.721 | 2.065 | 5.811 | 6.102 |
| CPU immediate | 1 | 21.5% | 0.759 | 1.058 | 5.821 | 6.153 |

Each run per case submitted 240 or 60 target draws with zero generation
changes after warm-up. The benchmark counts ordinary C++ allocations in the
render loop only. Native measured zero. CPU measured 240 or 60 allocations
for the same 8,294,400 bytes. COM, driver and over-aligned allocations are
outside this counter. The current Windows session denied DXGI ETW collection
and PresentMon was unavailable. Flush timing cannot establish scanout latency,
GPU utilization or application FPS.

## Recovery regression

The R2 implementation failed the small first invalidation test. A recreated
target cleared its entire background but drew only the 5 × 5 dirty rectangle.
The renderer now requests [retained contents](https://learn.microsoft.com/en-us/windows/win32/api/d2d1/ne-d2d1-d2d1_present_options)
in both modes and restores the whole client after creation, resize or loss.
DPI resets during a callback are deferred through the end of painting.

`control.render_recovery` injects `D2DERR_RECREATE_TARGET` at draw completion
12 times each for Image and the CPU canvas. It alternates presentation modes,
checks resource release and repaint scheduling, reads a pixel outside the
dirty rectangle, and verifies later partial paints reuse the target. A nested
DPI message tests deferred release. `control.lifecycle` checks dirty pixels
and the parent's own DPI invalidation. These are deterministic fault injections.
Physical adapter resets and real cross-monitor moves remain unverified.
