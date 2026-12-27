# Control library execution plan

**Status** · Active implementation plan
**Base commit** · `5dea6ea Prepare repository for control library phase`
**Roadmap** · [Control library plan](control_library.md)

This document turns the accepted control library design into small work units
that can be implemented and reviewed independently. The root maintainer owns
integration, acceptance, and the final branch update.

## Working rules

- Keep every public module independent from Win32 and Direct2D types.
- Keep public functions `noexcept` and return `view_ferry::ErrorCode` where an
  operation can fail.
- Preserve C++11 as the public baseline and check C++17 as a second language
  mode.
- Keep the existing borrowed control attachment model until a separate
  ownership decision is recorded.
- Add a module to `source/CMakeLists.txt` only after its public header, target,
  tests, and bilingual documentation are ready.
- Each work unit ends with focused tests, Debug and Release tests, a clean
  review of public headers, and an update to `docs/work_state.md` and its
  Chinese counterpart.

## Phase 1 work units

## Current execution status

- [x] VF-01 model contract and implementation
- [x] VF-02 ProgressBar extraction
- [x] VF-03 Control tree seam investigation
- [x] VF-04 source-tree integration and Debug/Release acceptance
- [x] VF-05 Label and Separator foundation controls
- [x] VF-06 Image foundation control
- [x] VF-07 model revision seam
- [x] VF-08 CheckBox and ToggleSwitch controls
- [x] VF-09 RadioButton and Slider controls
- [x] VF-10 ComboBox control
- [x] VF-11 ValueBinding foundation
- [x] VF-12 borrowed child-management seam
- [x] VF-13 Panel and ScrollView composition controls
- [x] VF-14 TabView control
- [x] VF-15 Toolbar control
- [x] VF-16 settings and simulated download example
- [x] VF-17 StatusBar control
- [x] VF-18 Menu and Dialog public contracts
- [x] VF-19 ListView model control
- [x] VF-20 Menu implementation
- [x] VF-21 Dialog implementation

## Runtime and controls

- [x] R1 Win32 frame pacing, resize invalidation and interactive presentation
- [x] R2 dirty-region clipping, target resize avoidance, resource caching and DPI
- [x] R3 control semantics, model snapshots, binding, target recovery and presentation comparison
- [x] R4 measured layout, responsive examples, scrolling and window themes
- [x] R5 [simulated download manager](../../examples/docs/settings_download_demo.md), task scheduling and window reopening
- [x] R6 [CMake installation](../quick_start.md), exported targets and [independent consumers](../../toolchain/installed_consumer/)
- [x] R7 [read-only synchronization across local processes](../protocol/observation_read_only.md), resume and [measurements](../measurements/r7_read_only.md)
- [x] R8 [host-authorized interaction and Agent access](../protocol/observation_interaction.md), receipts and [multi-process example](../../examples/docs/README.md)
- [x] R9 [Linux X11](../../source/main_windows/docs/linux_x11.md) and the shared [Task Tally example](../../examples/button_demo.cpp)

See the [R2 audit](../measurements/r2_rendering.md), [R3 comparison](../measurements/r3_presentation.md)
and [acceptance record](../work_state.md). The Windows backend keeps per-control HWNDs.

### VF-01 · Model contract and implementation

**Owner** · Model track
**Dependencies** · `ViewFerry::error` only

Deliver a public model module with these seams:

- shared `ModelRevision`, `ModelChange`, and `ModelObserver` types
- movable `ModelSubscription` with safe cancellation
- editable `MutableValueModel` for boolean, integer, real, and text values
- editable `MutableItemModel` for keyed display items
- monotonic revisions, no revision on failed or identical writes
- history queries that preserve every logical change
- callbacks invoked after commit and outside the model mutex

The module must compile when its public headers are included without any
control, window, renderer, or observation header. Tests cover value and item
operations, failed mutations, subscription cancellation, history, and
concurrent writers.

### VF-02 · ProgressBar extraction

**Owner** · Foundation controls track
**Dependencies** · existing `Control` and the download demo

Promote the demo progress bar into `source/progress_bar` with a public range
and value API. Keep the initial range `0..100`, reject invalid ranges, preserve
state on failed requests, and provide a Direct2D paint implementation that
handles empty, full, and narrow bounds. The download demo will consume the
public module after the module passes its focused tests.

### VF-03 · Control tree seam investigation

**Owner** · Root maintainer
**Dependencies** · current `Control` and `MainWindows` internals

Before adding `Panel` or `ScrollView`, document and test the existing borrowed
attachment rules. The first increment will cover parent and child attachment,
detachment ordering, focus traversal boundaries, and requests arriving during
detachment. No public ownership transfer is introduced in this increment.

The current test suite provides the accepted coverage for this work unit. The
`main_windows.controls` test covers borrowed attachment, reattachment after a
detach, native child creation, and operations rejected during shutdown. The
`main_windows.nested_controls` test covers native parentage, focus isolation,
layout-driven child movement, and rejection of parent detachment while a child
remains attached. VF-03 is complete only after the remaining lifecycle edges
have dedicated assertions for detach ordering and requests that race with
detachment. Focus changes and focus callbacks are covered by
`main_windows.focus`. Window shutdown is covered by
`main_windows.nested_close`, which verifies that parent and child controls are
both detached and destroyed once without making Win32's internal callback order
part of the public contract. VF-03 is complete for the current borrowed
attachment model. Any new focus traversal behavior must still be specified
through the public control contract before it is used by composite controls.

### VF-05 · Label and Separator foundation controls

**Owner** · Foundation controls track
**Dependencies** · existing `Control`, drawing backend, and VF-03 lifecycle seam

Deliver two backend-independent public controls. `Label` stores validated UTF-8
text, publishes its committed value, and uses DirectWrite through the Win32
Direct2D target. `Separator` exposes horizontal and vertical orientation,
publishes that state, and draws a one-pixel divider. Both controls support
detached values, attachment, detachment, observation publication, and public
header probes under C++11.

The focused tests are `label.text`, `label.lifecycle`,
`separator.orientation`, and `separator.lifecycle`. Debug and Release each pass
49 registered tests after the modules are added to the source tree.

### VF-06 · Image foundation control

**Owner** · Foundation controls track
**Dependencies** · `Control` and the shared drawing contract

Deliver an in-memory BGRA8 premultiplied pixel snapshot control. The public
contract accepts a `Size` and tightly packed pixels, rejects mismatched or
oversized buffers, exposes clear and readback operations, and publishes image
dimensions and presence. The Win32 backend creates a Direct2D bitmap for the
current snapshot. Tests cover invalid input, detached readback, attachment, and
cleanup.

### VF-07 · Model revision seam

**Owner** · Model track
**Dependencies** · VF-01 model contract

Expose `revision() const noexcept` on `ValueModel` and `ItemModel`. Built-in
mutable models return their synchronized revision, while legacy derived models
retain source compatibility through the default zero revision. Binding work
must use this seam to establish an ordered initial snapshot.

### VF-08 · CheckBox and ToggleSwitch controls

**Owner** · Form controls track
**Dependencies** · VF-03 lifecycle seam and existing input callbacks

Deliver two bool controls with detached state access, observation publication,
keyboard Space/Enter activation, mouse press handling, lifecycle tests, and
Direct2D rendering. `CheckBox` also exposes validated UTF-8 label text. Both
modules remain independent from Win32 in their public headers.

### VF-09 · RadioButton and Slider controls

**Owner** · Form controls track
**Dependencies** · VF-08 input and lifecycle seams

Deliver a RadioButton with explicit checked state and text. R3 groups sibling
buttons by a nonempty group name. An empty name keeps them independent.
Deliver a Slider with integer range, step, value clamping, horizontal or
vertical orientation, keyboard stepping, and pointer mapping. Both controls
publish state and have detached, lifecycle, rendering, and public-header tests.

### VF-10 · ComboBox control

**Owner** · Form controls track
**Dependencies** · `ItemModel` remains a later integration option

Deliver a selectable item snapshot with UTF-8 validation, an explicit
`NO_SELECTION` state, current-index validation, editable text, observation
publication, and Direct2D rendering. Preserve no-selection when items are first
loaded. Model-backed item synchronization remains a follow-up.

### VF-11 · ValueBinding foundation

**Owner** · Model track
**Dependencies** · VF-07 revision seam

Deliver a backend-independent `ValueBinding` and `ValueBindingTarget`. Binding
subscribes before reading the initial snapshot, applies newer revisions serially,
supports cancellation that waits for in-flight callbacks, and prevents stale
generations from updating a target. Target failures remain queryable through
`last_error()`.

### VF-12 · Borrowed child-management seam

**Owner** · Control runtime track
**Dependencies** · VF-03 Control tree seam

Add parent queries, direct-child counts, and protected attach/remove operations
for derived composite controls. MainWindows routes internal tree operations to
its UI thread, records the logical parent, preserves generation checks, and
clears the relationship during detachment. Tests cover registration, removal,
cross-parent rejection, and nested parentage without exposing HWND or
MainWindows pointers.

### VF-13 · Panel and ScrollView composition controls

**Owner** · Composition controls track
**Dependencies** · VF-12 child-management seam and layout constraints

Deliver `Panel` with borrowed children, pending records, child layouts, and
owner-thread relayout. Deliver `ScrollView` with one borrowed content control,
content and viewport sizes, clamped offsets, negative content positioning, and
observation state. Both modules include detached behavior, lifecycle, shutdown,
public-header, and boundary tests.

### VF-14 · TabView control

**Owner** · Composition controls track
**Dependencies** · VF-12 child-management seam

Deliver borrowed pages with titles, current-index selection, visibility
switching, observation state, and a Direct2D tab header. Pages must be removed
before explicitly detaching the TabView so the existing parent-child safety
rule remains observable.

### VF-15 · Toolbar control

**Owner** · Composition controls track
**Dependencies** · VF-12 child-management seam and layout constraints

Deliver borrowed toolbar items with layout, owner-thread relayout, item count
publication, background rendering, lifecycle, and shutdown tests.

### VF-16 · Settings and simulated download example

**Owner** · Example track
**Dependencies** · VF-11 binding and VF-13 composition controls

Add a public-controls example that combines Panel, Label, TextEdit, ComboBox,
Slider, CheckBox, ProgressBar, MutableValueModel, and ValueBinding. The task is
simulated and runs outside the UI thread. The example documents lifetime order
and builds through the Windows Debug and Release presets.

### VF-17 · StatusBar control

**Owner** · Foundation controls track
**Dependencies** · `Control` and observation publication

Deliver a text and progress status control with bounded progress, visibility,
observation properties, Direct2D rendering, and lifecycle tests.

### VF-18 · Menu and Dialog public contracts

**Owner** · Application controls track
**Dependencies** · MainWindows lifecycle and action observation

Record backend-independent contracts for menu command entries and modeless or
modal dialogs. The contracts define action sources, enabled and checked state,
owner-window borrowing, close races, result retention, and agent policy. Their
implementations remain separate work units.

### VF-19 · ListView model control

**Owner** · Model controls track
**Dependencies** · ItemModel and ValueBinding revision seams

Deliver a model-backed list control with cancellable model subscription,
revision-aware refresh, current-index selection, selected-item readback,
keyboard navigation, Direct2D rendering, and lifecycle tests. The control keeps
the model independent from the UI thread and ignores stale callbacks.

### VF-20 · Menu implementation

**Owner** · Application controls track
**Dependencies** · VF-18 Menu contract and action observation

Deliver validated command, separator, and submenu entries with enabled and
checked state, action sources, observation publication, Direct2D presentation,
and lifecycle tests. Detached menu operations retain ordinary Control
semantics after the owner has finished closing.

### VF-21 · Dialog implementation

**Owner** · Application controls track
**Dependencies** · VF-18 Dialog contract and MainWindows lifecycle

Deliver backend-independent dialog lifecycle and result handling with modeless
and modal modes, construct/open/close/join/result, close callbacks, state
transitions, and lifecycle tests. The first implementation keeps owner and
callback policy explicit without adding a second native HWND.

### VF-04 · Integration gate

**Owner** · Root maintainer
**Dependencies** · VF-01 and VF-02

Register completed modules in the source tree, add public-header probes, update
English and Chinese module indexes, and migrate the download demo to the public
ProgressBar. Run the smallest focused tests first, then the full Windows Debug
and Release suites. Use a fresh Linux build directory to check both portable and X11
configurations in a Linux shell.

## Acceptance gate for Phase 1

Phase 1 is complete when all of the following are true:

1. A C++11 translation unit can include each new public header independently.
2. Model writes from worker threads commit one ordered revision per logical
   mutation and never call observers while holding the model mutex.
3. Subscription cancellation and model destruction do not call a detached
   observer.
4. ProgressBar can be set, queried, attached, painted, and detached without
   exposing backend types.
5. Existing Button, TextEdit, MainWindows, and observation tests remain green.
6. Debug and Release CTest pass, public documentation links resolve, and the
   branch is clean before push.

## Follow-up order

List editing, binding shutdown and [background windows](../../source/main_windows/docs/README.md#show_inactive) passed integration.

Keyboard-only task entry passed on the installed Windows examples.

The optional task station passed cross-backend, receipt recovery and access tests.

Desktop SDK and station packages passed the two-way WSL check.

Both desktop backends passed the Gallery, task manager, form replay and archive checks.

Complete the [physical release checks](../measurements/desktop_sdk.md#physical-release-checks). Record actual capture and live resize intervals across mixed-DPI displays and run the station on two physical computers. Keep the development branch untagged pending the results.
