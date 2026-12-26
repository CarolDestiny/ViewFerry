# Win32 repaint after interactive move and resize

**English** · [简体中文](zh/resize_exit.md)

The [R1 change](r1_rendering.md) enables immediate Direct2D presentation
during the Win32 move and size loop. Its exit handler previously invalidated
every child, scheduling a repaint. Each child that had drawn during the
interaction also recreated its target.

The [exit handler](../../source/main_windows/src/win32_d2d1/main_windows_messages.cpp)
now clears the interactive flag and leaves existing update regions intact.
The [paint path](../../source/control/src/win32_d2d1/control_paint.cpp)
detects the changed presentation mode at the next draw. It restores the
full client after target recreation and continues with clipped updates on
later paints.

## Functional verification

[The resize exit test](../../source/main_windows/test/resize_exit.cpp)
changes the real Win32 window width using `SetWindowPos`. It checks the
stretched child's native size and prepares a small update rectangle before
sending the exit notification. The old handler expands that rectangle to
the full client. With the new handler the rectangle is preserved, a second
child remains clean, and the next dirty paint restores the full client in
normal mode. A later partial paint uses the same target. The test also
changes the theme and sends a DPI notification during an interactive draw
to check deferred resource release and repaint after exit. On the private
desktop, the new test and the targeted Win32 tests passed five consecutive
runs in GCC Release and MSVC Debug. The GCC group included seven tests,
including ScrollView and first-frame checks. The MSVC group included five.

## Submission timing

Windows 11 build 26300, GCC 16.2.0, Ninja and Release C++11 on a private
desktop. The two builds use the same test source, target and options. The
baseline uses the exit handler from `479bb1c`. The candidate changes only
that production source file for this comparison.

The `--measure` workload creates eight 380 × 30 native progress bars. Each
round draws four of them in interactive mode, sends `WM_EXITSIZEMOVE`,
counts the resulting update regions and processes pending paints.
It then invalidates the four bars again to exercise the next normal paint.
This timing workload sends the enter and exit notifications directly.
The functional test above also changes the native window size.

Each run warms up for four rounds and records 24 rounds. The counts below
are totals per run. The time columns report the median of the three
run-level percentiles. Time is measured from sending the exit notification
through processing the pending paints.

| Exit handler | Child update regions | Target rebuilds at exit | Rebuilds on next paint | Submit p50 (ms) | Submit p95 (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Eager descendant invalidation | 192 | 96 | 0 | 1.702 | 2.230 |
| Deferred mode switch | 0 | 0 | 96 | 0.045 | 0.056 |

The four controls still recreate their targets when they next draw.
If a control remains clean, the backend can keep its existing target.
These runs measure Win32 and Direct2D submission on an isolated desktop.
They do not measure physical input, screen pixels, compositor latency or
display frame rate.

## Reproduce

Build from the repository root and run the test and benchmark on a test
desktop.

```powershell
cmake --preset release
cmake --build --preset release --target vf_main_windows_resize_exit_test
ctest --preset release -R '^main_windows\.resize_exit$' --output-on-failure
1..3 | ForEach-Object {
    & .\build\release\source\main_windows\vf_main_windows_resize_exit_test.exe --measure
}
```

Use the same test source and CMake target for both revisions when comparing
handlers. Keep the results of timing runs separate from pass or fail criteria.
