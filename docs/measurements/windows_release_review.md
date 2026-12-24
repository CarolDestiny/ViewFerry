# Windows release candidate review

**English** · [简体中文](zh/windows_release_review.md)

> **Follow-up**　See the [fix verification](windows_stabilization.md) for `f66f870`. The [original review](https://github.com/CarolDestiny/ViewFerry/blob/e5a010ea909ed9f2e0b20d77bf86bdc9f7806748/docs/measurements/windows_release_review.md) below describes `827cb13`. Source line numbers refer to that baseline.

**Original recommendation — hold the first Windows candidate.** A worker can wait indefinitely for a
window command while a ComboBox popup is open. The installed download manager
can remain running after both windows close. Fix that path first, then settle
when window closure permits an application to release its controls.

Reviewed on 2026-12-24 at [827cb13](https://github.com/CarolDestiny/ViewFerry/commit/827cb131c49f40e23fca5d3bf5beeec5427d1b16).
The comparison with `main` at `e040491` covers 187 commits. The review
sampled the Windows runtime, public API and installation paths and exercised
the installed [Gallery](../../examples/docs/README.md) and
[manager](../../examples/docs/settings_download_demo.md). No release number,
tag or compatibility promise was assigned.

## Standards

The [coding standards](../coding_standards.md) require accepted synchronous
work to complete or be cancelled, including during shutdown. They also require
a clear end to callbacks before borrowed resources are released.

### S1 · A worker can lose its completion signal during a menu

**Release blocker. Reproduced in Debug and Release.**

1. Start the installed manager with an empty queue. Open **+ New task**,
   focus **Mirror** and press F4. Confirm the native menu is active.
2. Post `WM_CLOSE` to the manager while the menu remains open. Target the
   manager directly since a click elsewhere can first dismiss the popup.
3. Wait for the manager HWND to disappear. Cancel the popup and close the
   remaining form. The process was still running five seconds later.
   The harness ended only its own child. Keeping focus in Mirror without
   opening the menu let the same application exit normally.

The [form destructor](../../examples/download_manager/add_dialog.cpp#L222)
waits for `destruct()`. The [dispatcher](../../source/main_windows/src/win32_d2d1/main_windows_messages.cpp#L170)
posts selected operations to an HWND and the rest to the thread. The
[popup](../../source/combo_box/src/win32/combo_box_popup.cpp#L98) runs
`TrackPopupMenuEx`. A native modal loop can discard messages addressed only
to the thread. [Microsoft documents this constraint](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-postthreadmessagew#remarks).
The waiting caller has no independent completion path.

A separate application linked only installed targets. Each row used a fresh
process and one worker. The probe verified menu state with `GetGUIThreadInfo`.

| Worker request | Result in both builds |
| --- | --- |
| `set_title()` with no menu | Returned successfully |
| `size()` with the menu open | Returned while the menu was open |
| `set_title()`, `close()` or `destruct()` with the menu open | Each still waiting 2.5 seconds after cancellation, while the HWND answered `WM_NULL` |

**Retest.** Provide a dispatch path that survives native modal loops and
window teardown. Every accepted operation must complete exactly once with
its result or an explicit rejection. Test modal menus, move/size loops,
close races and reentrant callbacks. Preserve the existing rejection of
unsafe destruction inside a callback. A timeout alone would leave a pointer
to a caller's stack request in the queue.

### S2 · The close notification precedes child cleanup

**Resolve before freezing the lifecycle contract.** On native close the
[parent handler](../../source/main_windows/src/win32_d2d1/main_windows_close.cpp#L25)
signals [`wait_closed()`](../../source/main_windows/src/main_windows_commands.cpp#L211)
during `WM_DESTROY`. A test held a child's `on_destroy()` at a synchronization
point and observed `wait_closed() == SUCCESS` before releasing the callback
in both builds. It kept both objects alive. No crash was needed to verify
the order.

The [window guide](../../source/main_windows/docs/README.md#wait_closed)
describes a close notification. The API index also calls it a wait for
destruction. Treat it as a notification today. Keep controls alive until
their callbacks and callers finish and `destruct()` succeeds. Define one
guarantee and test it with a blocked child callback. Document which calls
can overlap `destruct()`. The audit's `sdk.close_order` test deliberately
checks the stronger guarantee.

### S3 · Public declarations and documentation

The [model](../../source/model/include/view_ferry/model.hpp) and several
[observation](../../source/observation/include/view_ferry/observation.hpp)
headers define types inline in the namespace, outside the two-level format.
The [Control guide](../../source/control/docs/README.md) omits `parent()`
and `child_count()`. The [Dialog guide](../../source/dialog/docs/README.md)
lacks an API index, example and the `INVALID_STATE` result before a value
is available. [`state()`](../../source/main_windows/src/main_windows_state.cpp#L6)
maps failed dispatch to `FAILED` and discards the error code. Document
this distinction or add a checked query.

The review diff itself passed `git diff --check`. The full branch comparison
still flagged an extra terminal blank line in `docs/plans/control_library.md`,
`examples/two_windows_demo.cpp` and the `nested_close.cpp` and `two_windows.cpp`
window tests. These predate the review.

## Spec

| Area | Evidence and remaining work |
| --- | --- |
| Context menu | The [accepted list](../plans/control_library.md#first-complete-milestone) includes `ContextMenu`. The installed [Menu](../../source/menu/include/view_ferry/menu.hpp) is an inline control. The ComboBox popup is private. Implement a public context menu or explicitly defer it before claiming full coverage. |
| Custom models | [`ValueModel` and `ItemModel`](../../source/model/include/view_ferry/model.hpp#L57) require `subscribe()`. An external C++11 subclass cannot construct the incomplete subscription state or call private `install()`. Delegating to a built-in model works. Provide a supported notification mechanism and test independent implementations, including cancellation. |
| Custom drawing | [Design](../design.md#rendering-paths) describes a selectable backend drawing context. [Windows](../../source/control/src/win32_d2d1/control_paint.cpp#L218) uses direct D2D for native painters. Public `Control::on_draw` gets a CPU surface uploaded as a bitmap. An override on a derived Button received zero callbacks while a plain Control received four in Release and five in Debug. Document the portable path and keep the native extension pending. |
| Nested wheel | At 844 × 600 with TextEdit focused, sending a wheel notch with preview coordinates to the focused HWND moved the page 48 units and left the preview at zero. Delivery to the preview child moved its content 48 units. [The handler](../../source/control/src/win32_d2d1/control_messages.cpp#L127) follows the recipient's ancestors. Check both [focus routing](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-mousewheel) and pointer routing before promising hover scrolling on every system. |
| Test coverage | [Gallery smoke](../../examples/control_gallery_demo.cpp#L461) checks layout and programmatic commands. [Manager smoke](../../examples/download_manager/smoke.cpp) exercises queue semantics and window recreation. Neither covers S1. Add the native popup and close-order cases to regression testing. |

### Windows capability matrix

All 18 built-in Control types below appear in the Gallery. The last two
entries are application facilities. The checks column gives examples of
existing coverage. A value or lifecycle check cannot establish pixel accuracy.

| Types | Available in the reviewed build | Checks or gap |
| --- | --- | --- |
| Button, TextEdit | Activation, UTF-8 input and editing | [Button](../../source/button/test/interaction.cpp), [editor](../../source/text_edit/test/lifecycle.cpp) |
| Label, Image, Separator, ProgressBar | Text, BGRA pixels, dividers and progress | Measurement, value and lifecycle checks. No individual visual baseline for every type |
| CheckBox, ToggleSwitch, RadioButton | Binary values and grouped choices | First two have value and lifecycle checks. [Radio input](../../source/radio_button/test/lifecycle.cpp) also exercises gestures |
| ComboBox, Slider | Editable dropdown and dragging | [Popup](../../source/combo_box/test/interaction.cpp), [drag](../../source/slider/test/interaction.cpp), S1 open |
| Panel, ScrollView, TabView, Toolbar | Responsive layout, nesting and navigation | Layout, lifecycle and selected pixel checks. Wheel delivery depends on the recipient |
| ListView, Menu, StatusBar | Model selection, vertical actions and feedback | List scrolling, menu input and status values |
| Dialog | Application-provided content and result lifecycle | [Lifecycle](../../source/dialog/test/lifecycle.cpp). Application owns native modality |
| ContextMenu | Missing from installed API | No independent interaction test |

## Packaging and long-running use

- **Static SDK.** Relocation, `find_package(ViewFerry CONFIG REQUIRED)`
  and rebuilding the examples worked. An MSVC parent using
  [`add_subdirectory`](../CONTRIBUTING.md#embedding-the-source-tree)
  built with `BUILD_SHARED_LIBS=OFF`. With it set to `ON`, the control
  DLL failed to link with `LNK1181` on `view_ferry_drawing.lib`. Make the
  static choice explicit or diagnose unsupported Windows shared builds.
- **Versioning.** A versioned lookup reported `version: unknown`. The
  [installer](../../CMakeLists.txt#L45) provides no package version file.
  Add version and compatibility checks once a release policy is chosen.
- **History.** A hidden window with one ProgressBar and no subscribers
  recorded revision 40,010 after 40,000 writes cycling through 0–100.
  Release process private bytes rose from about 1.4 to 10.2 MiB and fell
  after destruction. The [history contract](../../source/observation/docs/README.md)
  retains each revision for the window lifetime. This explains growth
  during use. Keep ordered delivery intact and measure a longer session
  before selecting a retention policy.

## Verification record

Windows 11 build 26300, x64, Core i9-14900HX, MSVC 19.51, CMake 4.4.2,
Ninja. Fresh Debug and Release builds used separate prefixes renamed to
`ViewFerry SDK`. The [quick start](../quick_start.md#windows) and
[consumer checks](../CONTRIBUTING.md#checking-the-installed-package)
describe the commands. For the full suite configure with `BUILD_TESTING=ON`.

| Check | Result |
| --- | --- |
| Installed files per configuration | 39 matching headers, 27 libraries, 28 targets, 10 executables, license, notice and both quick starts |
| Installed MSVC clients and demos per configuration | C++14/17 clients 2/2, five installed smoke runs and five rebuilt example tests passed |
| Relocated GCC 16.2 package | C++11/17, Windows headers first, Unicode and `NOMINMAX` combinations 312/312. All 28 targets linked. Two client builds with exceptions disabled passed |
| [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51516506944) at `712e6f8` | 99/99 each. Only Markdown changed through `827cb13` |
| Local isolated CTest | Release 91/99. Debug 90/99 initially, 91/99 on rerun. Seven pixel checks failed and the 10 s lifecycle test timed out. The extra Debug ComboBox timeout did not recur in five focused runs per configuration |
| Separate audit probes | 7/12 per configuration. Four failures reproduce S1. One tests the stronger S2 condition. These probes were outside the 99 registered tests |

The lifecycle executable passed separately in 42.7 s Debug and 48.6 s
Release. Isolated HWND messages exercised 16 repeated task clicks, a slider
drag, theme and toolbar changes, widths from 320 to 940, sample downloads,
opening a form, compact mode and reopening. The checks used window geometry,
responses and process exit. They did not verify on-screen smoothness, physical
mouse capture, cross-monitor DPI or every rendered pixel. The tests never
switched the input desktop.

The local reproduction archive is `build/rc-review-827cb13/ViewFerry-Windows-review-827cb13.zip`
on the review machine. It contains an independent CMake project, an isolated
desktop launcher and per-test logs. An extracted Release build reproduced the
same five failures. Generated files stay outside Git.

**Next work unit at review time** — fix S1, add bounded regression tests and rerun the
installed manager before reconsidering the release.
