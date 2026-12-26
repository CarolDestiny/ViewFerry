# Windows development SDK review

**English** · [简体中文](zh/windows_sdk.md)

The Windows SDK at `e8f4b4a` closes the public extension gaps in the
[first review](windows_release_review.md). `f0bd737` updates the installed
quick starts. The [CMake package](../quick_start.md) identifies itself as
`0.1.0` and accepts `0.1.0 EXACT`. This development version carries no
cross-build ABI guarantee. Rebuild the library and application together
after the addition of `Control::on_context_menu`. No release tag was created.

## Try the extensions

1. Run the [installed consumer checks](../CONTRIBUTING.md#checking-the-installed-package).
   [Application-owned models](../../toolchain/installed_consumer/custom_model.cpp)
   use `ModelChangeSource` with `ValueBinding` and `ListView`. The
   [concurrency test](../../source/model/test/change_source.cpp) delays
   the first writer until the second has requested delivery. Observers receive
   revisions 1 and 2 exactly once. It also exercises reentrancy, cancellation
   during a callback and 4,000 changes from four writers.
2. Start `view_ferry_control_gallery_demo.exe`. Scroll to **Sample throughput**
   and right-click the [chart](../../examples/gallery_chart.hpp). Select
   **Bar chart**, press Shift+F10, turn **Show grid** off and press Escape
   the next time the menu opens. The choices persist. Check the theme and
   try the narrow layout. The samples are fixed.
3. [D2D1Control](../../source/control/docs/d2d1_control.md) draws on a borrowed
   target while built-in controls keep their direct painters. The Windows
   [menu test](../../source/menu/test/context_menu_interaction.cpp) exercises
   right-click, the Menu key, both F10 message paths, native pointer and
   keyboard requests, cancellation and shutdown. The [popup](../../source/menu/docs/context_menu.md)
   supports one level of commands.

## Visibility and first paint

A local Release audit occasionally exceeded the 2.5 s response limit after
reopening the manager from compact mode. On Windows 11 build 26300, MSVC
19.51 x64, a private Win32 desktop and simulated tasks, a diagnostic run
measured the first synchronous `WM_NULL` round trip after the reopened
manager became visible. The diagnostic probe allowed 15 s to capture slow
responses. These are five local samples per build, in milliseconds.

| Implementation | Samples | Median |
| --- | --- | ---: |
| `35be054`, synchronous child updates | 2484, 2484, 2297, 2375, 2453 | 2453 |
| `e8f4b4a`, background only during show | 2016, 1969, 1985, 1969, 1984 | 1984 |

Separate instrumentation of the same scenario timed `ShowWindow` at
2,000–2,016 ms on reopen. The previous recursive `UpdateWindow` took another
266–281 ms in two trials. The [visibility command](../../source/main_windows/src/win32_d2d1/main_windows_visibility.cpp)
now updates the exposed background and leaves child painting to the message
loop. The original 2.5 s check passed five consecutive runs. Native activation
can still delay the call. These timings cover response on an inactive desktop,
not frame rate or time to first visible pixels.

The [first-frame test](../../source/main_windows/test/show_first_frame.cpp)
pauses the child painter and checks that `show()` returns successfully before
releasing it. The old implementation failed this check. The new one passed
12 consecutive runs.

## Verification

Both Debug and Release passed the following checks.

| Environment | Result per configuration |
| --- | --- |
| [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51873928138) | 111/111 tests, 4/4 installed consumers, 6/6 rebuilt examples |
| [Linux CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51873928183) | 53/53 X11, 46/46 portable, 4/4 consumers, 1/1 rebuilt example |
| [Drawing CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51873928164) | Windows, Ubuntu and macOS passed |
| Local relocated SDK | GCC 16.2 C++11/17 and MSVC 19.51 C++14/17 each compiled 41 headers separately and passed four consumers. MSVC also passed six installed checks, six rebuilt example checks and 12 independent audit cases. |

The independent Gallery probe now expects 61 descendants, up from 58, and
checks placement of the chart below its caption. The extracted Release SDK
passed the Gallery menu paths and manager popup shutdown. Its 115 files matched
the installation.

Local GCC on an [isolated desktop](../../toolchain/isolated_ctest/README.md)
passed 103/111 per configuration. The same seven pixel readbacks failed as
in [stabilization](windows_stabilization.md), and the 36-window test exceeded
10 s. Running the executable separately succeeded in 40.46 s Debug and 38.37 s
Release. A separate 18-window comparison saw similar USER/GDI growth with
bare Win32 and the SDK. Counts alone cannot establish a library leak.

## Form SDK at `90feb1c`

The seven new user edit callbacks change virtual interfaces. Rebuild applications
against the matching SDK. In the [Gallery](../../examples/gallery_inputs.hpp)
edit the file name, choose a mirror and change the speed while a task runs.
The file and mirror preview should follow the edits. Turning the limit off
disables the slider. The worker reads the current speed on its next step.

| Environment | Result in each of Debug and Release |
| --- | --- |
| [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51879159241) | 125/125 tests, 4/4 installed consumers, 6/6 rebuilt examples |
| [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51879159265) | 59/59 X11, 50/50 portable, 4/4 consumers, 1/1 rebuilt example |
| [Drawing](https://github.com/CarolDestiny/ViewFerry/actions/runs/51879159299) | The consistency check passed on Windows, Ubuntu and macOS. |
| Relocated SDK | GCC and MSVC checked 41 standalone headers and passed 4/4 consumers. Fresh MSVC builds also passed 6/6 installed checks, 6/6 rebuilt examples and 12/12 independent review cases. |

All 116 files extracted from `ViewFerry-win64-msvc-0.1.0-90feb1c-review.zip`
matched the Release installation byte for byte. The extracted Gallery passed
three menu input paths. The manager closed with a popup open and passed five
normal reopen probes. The original 2.5 s check passed five more times on the
installed build.

Local GCC passed 117/125 on a private desktop. The same seven readbacks
failed. The lifecycle test hit its 10 s timeout and succeeded separately in
54.64 s Debug and 36.44 s Release. Both full runs passed ComboBox interaction.
One additional Debug run failed to highlight the second popup row.

## Editable controls at `38020aa`

The [control table](../controls.md) covers 18 attachable Windows controls.
A single model now supplies the ListView, ComboBox and Menu in the
[installed consumer](../../toolchain/installed_consumer/custom_model.cpp).
The [Gallery input test](../../examples/test/gallery_inputs.cpp) inserts
two characters into the middle of a filename, verifies two model revisions
and navigates past an offline mirror. The [worker test](../../examples/test/gallery_task.cpp)
presses Start 25 times, checks that one task starts, switches the speed to
maximum, waits for both progress values to reach 100, restarts and closes
while the new task is active.

| Environment | Result per configuration |
| --- | --- |
| [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51883470144) | 134/134 tests, 4/4 consumers, 6/6 rebuilt example checks |
| [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51883470076) | 64/64 X11, 55/55 portable, 4/4 consumers, 1/1 rebuilt example |
| [Drawing](https://github.com/CarolDestiny/ViewFerry/actions/runs/51883470098) | Passed on Windows, Ubuntu and macOS |
| Local SDK | GCC 16.2 and MSVC 19.51 compiled 45 installed headers in both language modes and passed 4/4 consumers. MSVC passed 6/6 installed checks, 6/6 rebuilt examples and 12/12 independent cases. |

Both GCC builds passed the same 21 focused tests three times. The private
desktop suites each passed 126/134. The seven known readbacks still failed.
The 36-window program exceeded its 10 s limit and passed separately in
48.60 s Debug and 40.45 s Release. A separate WSL portable Debug build
passed 55/55 under AddressSanitizer and UndefinedBehaviorSanitizer.

All 121 files extracted from `ViewFerry-win64-msvc-0.1.0-38020aa-review.zip`
matched the Release installation. The Gallery chart menu checks and manager
shutdown with an open popup passed on the extracted build. MSVC rebuilt all
four consumer tests and six example checks from a second extraction under
`试用 目录`. All ten passed with spaces and Chinese characters in the path.

### Simulated task pacing

On Windows 11 build 26300 with MSVC x64 Release, a local external probe ran
the packaged Gallery in three separate private desktops per build. It sent
directed child-window messages and tracked the worker thread. Each slow run
accepted one worker across 24 additional clicks. A separate task began at
the minimum rate for 1.5 seconds before a directed drag to the maximum.
The last trial in each process closed the window during an active transfer.

| Build | Slow run (ms) | Fast restart (ms) | Time after drag (ms) | Shutdown (ms) |
| --- | ---: | ---: | ---: | ---: |
| `66f1989`, wait after each update | 10905 | 1559 | 1429 | 238 |
| `38020aa`, steady-clock deadlines | 10025 | 1020 | 920 | 220 |

Entries are medians of the three process runs. A separate harness compiled
the packaged example source and read the progress property. Its three fast
samples ranged from 94.65 to 100.76 steps per second after the change.
The reported intervals describe simulated work and include scheduling
effects. They do not measure visible frame intervals or network speed.

## Editing while a task runs

In `9d93b4b` the [Gallery list](../../examples/gallery_list.hpp) supports
renaming, conflict recovery and cancellation. Rebuild applications and
derived controls to use the new TextEdit and ListView virtual hooks.
The [interaction test](../../examples/test/gallery_list.cpp) drives a real
window with directed messages. It checks committed Chinese text, undo
isolation and 14 revisions, including a worker inserting, moving, renaming
and removing rows. Closing the editor does not save its draft.

- [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51887162024)
  passed 142/142 and [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51887161917)
  passed X11 67/67 and portable 58/58 in each configuration. WSL passed
  58/58 with ASan and UBSan.
- Each relocated MSVC configuration passed 4 consumers, 6 installed demo
  checks, 6 rebuilt example checks and 12 independent SDK probes. We
  compared 45 headers and checked all 122 files after extracting the
  Release archive. A second extraction to a path with Chinese characters
  and spaces passed all 4 consumers and 6 rebuilt examples.
- Three external Release runs kept a single task through 24 additional
  start clicks. Fast restarts took 1004.5 to 1009.5 ms. Shutdown during
  work took 211.3 to 248.9 ms. Native window bounds put the list and
  editor in one column at 643 client pixels and two at 644. The probes
  used a private desktop, with no system pointer or keyboard injection.
- Both GCC configurations passed 36 focused cases three times. Each
  full private desktop run passed 134/142. The same seven pixel checks
  failed. The 36-window lifecycle case exceeded its 10 s timeout and
  passed separately in 42.55 s Debug and 36.46 s Release.
- In [the initial build](https://github.com/CarolDestiny/ViewFerry/actions/runs/51886179661),
  allocation failure injected into the MSVC Debug iterator proxy terminated
  a default vector constructor. `28e09f2` copies listeners inside the
  exception boundary. The [test](../../source/model/test/builtin_subscription.cpp)
  now fails each allocation in turn, checks the unchanged output and
  history and then verifies a single successful removal. The original
  timeout remains in place.

### Model history readback

The two built-in models retain every revision. `9d93b4b` uses the exclusive
cursor as the offset into a contiguous change log. A failed allocation keeps
the previous output. Read costs below compare `28e09f2` and `9d93b4b` on an
i9-14900HX, Windows 11, MSVC x64 Release, with the reader pinned to logical
processor 8. The item model repeatedly changed one row and the value model
wrote integers. Each accumulated 200,000 revisions.

| Model | Records returned | Before | After |
| --- | ---: | ---: | ---: |
| Item | 0 | 181.66 µs | 24.22 ns |
| Item | 1 | 178.51 µs | 30.08 ns |
| Item | 32 | 178.23 µs | 39.84 ns |
| Value | 0 | 189.07 µs | 24.61 ns |
| Value | 1 | 188.75 µs | 29.30 ns |
| Value | 32 | 189.35 µs | 38.28 ns |

Each number is the median of three process medians. Each process timed
11 batches of 256 queries per range using a reserved output buffer, and
checked content and order outside the timed loop. The comparison on
logical processor 0 also favored short suffixes. Full copies of 6.4 MB
varied across cores. This test excludes allocation of the initial buffer,
concurrent writers and painting.

## Background windows and private desktop diagnostics

Use [`show_inactive()`](../../source/main_windows/docs/README.md#show_inactive)
for a preview or a progress window that should open without requesting
activation. Ordinary `show()` retains its original behavior.
[The focus test](../../source/main_windows/test/show_inactive.cpp) checks
the native flags, previous input focus and subsequent interaction.
The [first paint test](../../source/main_windows/test/show_first_frame.cpp)
blocks a child painter and checks that both display requests can return.
[The X11 test](../../source/main_windows/test/x11_inactive.cpp) runs a
test window manager in a separate Xvfb instance and inspects the initial
focus hint before mapping. Real window managers decide how to use this hint.

On Windows 11 build 26300 the [36-window test](../../source/main_windows/test/repeated_lifecycle.cpp)
runs 12 batches of three windows. GCC 16.2 results below are elapsed
seconds on an inactive private desktop at `58931cd`. The ordinary test
keeps its 10 s limit. We timed the same executable separately to completion.
The additional `--inactive` case checks that each window reports visible.

| Configuration | Ordinary display | Inactive display, three runs |
| --- | ---: | --- |
| Debug | 48.56 | 0.12, 0.10, 0.11 |
| Release | 38.50 | 0.07, 0.08, 0.07 |

A standalone Win32 comparison with no ViewFerry dependencies took 46.54 s
with `SW_SHOW`. Of that, 46.335 s was spent inside `ShowWindow` and 2.2 ms
inside `UpdateWindow`. The native `SW_SHOWNOACTIVATE` comparison completed
in under a second. The library uses `SetWindowPos` with `SWP_NOACTIVATE`.
These are observations on an inactive desktop, unsuitable for estimating
normal desktop latency.

A second independent comparison painted two opaque swatches in four
sibling windows. Across three runs the GDI and Direct2D DC bitmap paths
each returned the expected colors in 36/36 samples. Both retained
Direct2D HWND targets, with and without immediate presentation, reported
occlusion in 36/36 samples. Creation and `EndDraw` succeeded, but
`GetPixel` and `BitBlt` both returned black. Pumping messages and calling
`DwmFlush` did not change that result. This reproduces the readback
limitation independently. Individual failures in the seven pixel tests
still require verification on a visible desktop.

## Before release

Physical mouse capture, cross-monitor DPI and frame pacing still need a
display test. [History storage](observation_storage.md) grows with the number
of committed revisions. [Paged reads](observation_pages.md) bound each output
batch while retaining the complete log.
