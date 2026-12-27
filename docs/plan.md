# ViewFerry roadmap

**English** · [简体中文](zh/plan.md)

[Project home](../README.md) · [Design](design.md)

First, verify that a running application can open and close windows at any time. Then extend the same small program with custom controls, read-only observation, remote actions, and agent access. The sequence below is a proposed development plan.

## Stage 1 · Give each window its own thread

**First demo.** A console program continuously prints a counter. An application thread creates windows A and B. Close A and verify that B still responds to dragging and repainting. Close B and verify that the console keeps counting until the application exits on its own.

### Suggested implementation order

- [x] Set up the [control](../source/control/include/view_ferry/control.hpp) base class and [main_windows](../source/main_windows/include/view_ferry/main_windows.hpp) entry point. Verify that a caller can include the headers and derive a control.
- [x] Verify the minimal window example covers construction, display, close requests and waiting for exit through the lifecycle and two-window tests.
- [x] Get one top-level window running. Record caller and window thread IDs. Identify where the caller learns about successful creation, failure, and closure.
- [x] Set and read the title synchronously across threads. Repeat on the window's own thread to verify it never waits on itself.
- [x] Run the same visual scenes on each renderer. Check geometry, text metrics, clipping, colors and edge coverage. Verify native presentation separately.
- [x] Open a second window. Test closing from the UI, requesting closure from code, waiting for exit, and cleaning up after a failure.
- [x] Repeatedly create and close groups of windows. Record thread IDs, GUI resource counts, and committed memory observations.
- [x] Verify a user-initiated close leaves the runtime queryable until `destruct()` joins the UI thread, then construct again.
- [x] Inject a window-class registration failure, verify thread cleanup, and construct successfully after removing the conflict.
- [x] Add renderer-independent position and client-size access with Win32 round-trip tests.
- [x] Compile the unsupported backend on Linux or WSL and verify its public error contract.
- [x] Label the current visual scene, CPU reference regression, and Win32 native presenter checks separately.

### Acceptance checks

| Action | Expected observation |
|---|---|
| Create two top-level windows from a worker thread | The windows have distinct UI thread IDs. The main thread never needs to pump messages. |
| Pause briefly inside a test callback in A | B handles input and repaints while the console continues counting. |
| Set the title from a worker and immediately read it without intervening writes | The read returns the value just written. |
| Set and read the title on the owning UI thread | Both calls return normally. |
| Wait for A on one thread while another uses B | The wait returns when A closes. B remains usable. |
| Close A while two workers submit updates with logging disabled | Each accepted request returns its own completion or cancellation code. No thread waits indefinitely. |
| Simulate creation failure and try again | The caller gets an error code, any started thread exits, and the next attempt succeeds. |
| Repeatedly create and close groups of windows | Record thread count, handle count, and memory use. Check for sustained growth. |

Keep records of the environment, thread IDs, shutdown order, and failure paths. This stage needs no custom buttons, layout system, or networking.

## Stage 2 · Reproduce the original prototype's interaction

**Demo.** An application object holds a button, text field, and result line as ordinary members. The user types “你好世界” (“Hello, world”) and clicks the derived button. The button reads the field, updates the result line, and prints the text to the console.

- [x] Implement a minimal Button with UTF-8 text, mouse and keyboard activation, cancellation, and a private Windows Direct2D appearance. Preserve the raw input and public custom-drawing APIs for later work.
- [x] Add basic text editing and display. Start with pasted Unicode text. Verify input method composition, caret placement, selection, and scrolling separately.
- [x] Connect the derived button to the field through a typed reference. Verify the public API needs no untyped application pointer.
- [x] Test reads and writes from a callback in the same window, worker updates, control detachment, and messages arriving during shutdown.

**Pass criteria.** One click invokes one callback. Two clicks produce two outputs even when the text stays the same. Detached controls ignore stale events. Both window-first and control-first teardown complete safely. The [typed button example](../examples/text_edit_button_demo.cpp) connects a button to a UTF-8 editor and a result label.

## Stage 3 · Reconstruct the UI within one process

**Demo.** Enter text before connecting an in-process observer. Then edit the text, click the button, and remove a control. The observer receives only a snapshot and change records.

- [x] Assign an identity to each control attachment. Distinguish additions, property changes, removals, and user actions.
- [x] Keep updating during the transition from snapshot creation to subscription. Check for consecutive revisions.
- [x] Drop a change record and recover with a fresh snapshot. After replacing a button, verify the new button never receives a click for the old one.
- [x] Define a platform-independent layout contract for fixed, percentage, stretch, and anchored geometry. Keep resolution deterministic and independent from a renderer.
- [x] Apply the layout contract to root and nested controls on the owning UI thread while preserving direct geometry APIs.
- [x] Reapply stored layout constraints when a top-level or parent control client rectangle changes. Verify nested reflow through the existing geometry observation path.
- [x] Clear a stored layout policy explicitly and verify the control returns to manual geometry updates.
- [x] Provide an explicit relayout request with deterministic attachment order and a first-error result.
- [x] Verify sibling layout changes follow attachment order through the observation change stream.
- [x] Verify an explicit `relayout()` publishes restored geometry through the observation change stream.
- [x] Check the layout control APIs in the C++11 public-header and mixed-language toolchain tests.
- [x] Register the layout module in the root English and Chinese entry points.

**Pass criteria.** Compare the shareable control trees on the observer and host. Types, hierarchy, and agreed fields match. Replaying state never repeats application logic. Record the byte counts for a minimal snapshot and a single change.

## Stage 4 · Observe from a second machine

R7 and R8 exercise the session and action contracts between local Windows
processes. The [optional task station](../examples/docs/remote_station.md) carries the same requests across a mutually authenticated connection. Windows and Linux have exchanged live pages on one computer. A physical two-machine trial remains open.

**Demo.** Connect a second machine while the host runs. The client draws the window locally. The host keeps working through a disconnect, and the client displays current state after reconnecting.

- [x] Start with controls both sides recognize. Clearly mark unsupported custom controls.
- [x] Define a transport-independent host/viewer session boundary around snapshots and changes, including reconnect recovery and unsupported-control placeholders.
- [x] Add a transport-independent session decision model for snapshot, change-stream, and rejection selection.
- [x] Evaluate viewer control capabilities by logical identity while preserving original types and properties for unsupported placeholders.
- [x] Record the encoded size of a deterministic minimal snapshot and one property change through the observation wire envelope, separating payload bytes from the complete frame.
- [x] Exercise one host publisher subscription handoff, replay consecutive changes to a viewer replica, and recover a replica after a dropped change with a fresh snapshot.
- [x] Define a transport-independent sharing policy, visible-control filtering, and read-only action permission decision.
- [x] Reject a filtered change batch when a hidden revision would create a gap, requiring a fresh filtered snapshot.
- [x] Adapt the host subscription handoff to return a filtered baseline and its exact revision cursor together.
- [x] Validate action requests before execution and reject read-only or hidden targets without application side effects.
- [x] Record an accepted action in host order while keeping rejected requests out of the observation action stream.
- [x] Define a callback handoff after logical action recording and keep handler failures separate from observation state.
- [x] Add a transport-neutral frame delivery seam with ordered validation and retry-safe sink handoff.
- [x] Connect an in-memory `ObservationHost` publisher to the session decision and frame seam.
- [x] Reconstruct a viewer baseline for access-filtered publishing and fall back to a filtered snapshot across hidden revisions.
- [x] Convert a connection acknowledgement into a reconnect hello and verify that later publishing excludes acknowledged changes.
- [x] Expose transport-neutral send diagnostics that distinguish retrying the same frame from reconnecting a closed session.
- [x] Bound a connection batch by frame count and complete-frame bytes before copying pending storage.
- [x] Expose connection-local delivery, retry, and rejection counters without making network claims.
- [x] Reject controller actions carrying a stale observed revision before recording or callback notification.
- [x] Expose callback invocation and error results without rewriting a committed observation action.
- [x] Define repeated callback notification as an explicit at-least-once attempt and cover it with a test.
- [x] Preserve the recorded action value when host state changes before callback notification.
- [x] Serialize concurrent `ObservationHost` operations and verify consecutive history under reader and writer threads.
- [x] Atomically compare an action's expected revision with host append order so concurrent controllers cannot both commit the same observed revision.
- [x] Serialize replica apply and snapshot operations and verify concurrent viewer reads during ordered replay.
- [x] Verify filtered subscription snapshots and exact cursors remain paired during concurrent host updates.
- [x] Let applications opt into sharing and select visible content. Have the host reject actions from read-only clients.
- [x] Measure initial connection, idle time, a one-line edit, continuous progress updates, and reconnection separately.

**Pass criteria.** The client reproduces the sample UI without the application's business logic. The host sends no window screenshots. Inspect the actual payload for a single field change and report traffic for each scenario. Set numerical bandwidth goals after the first measurements.

## Stage 5 · Process remote actions on the host

**Demo.** A local user, an interactive client, and a read-only client see the same window. A remote click request produces one line of output on the host. All authorized observers receive the result.

- [x] Define focus and text editing policies. Start with button actions and enable editing later if needed.
- [x] Check target validity, current availability, and permissions. Record concurrent actions in the order the host actually processes them.
- [x] Test stale targets, unauthorized attempts by viewers, disconnects during requests, and host shutdown.

**Pass criteria.** Rejected requests have no application side effects. Two genuine clicks execute in host order. Clients never take over after disconnection or blindly retry actions with unknown outcomes.

## Stage 6 · Let an agent use the same window

**Demo.** An agent locates a button by name and role, invokes an allowed action, and reads the result line without locating anything in a screenshot.

- [x] Expose a limited set of queries, actions, and results. Reuse host validation for remote actions.
- [x] Add a hidden field and a forbidden action. Check that queries, subscriptions, and action results all respect permissions.

**Pass criteria.** Agent actions and local clicks invoke the same application callback. Read-only identities cannot act. Responses exclude restricted content. Verify the behavior before choosing an integration protocol.

## Stage 7 · Build the general desktop control library

This stage expanded the initial control prototype into a reusable desktop
control library. The detailed design and phase order are maintained in
the [control library plan](plans/control_library.md).

- [x] Establish child ownership, focus traversal, and input routing for
  composite controls.
- [x] Add the thread-safe editable value and item model seam with revisions and
  subscriptions.
- [x] Add foundation controls `Label` and `Separator`.
- [x] Add the foundation control `Image`.
- [x] Promote the download progress bar into the public `ProgressBar` module.
- [x] Add form controls `CheckBox`, `ToggleSwitch`, `RadioButton`, `Slider`, and `ComboBox`.
- [x] Add composition controls `Panel` and `ScrollView`.
- [x] Add composition controls `TabView` and `Toolbar`.
- [x] Add `ListView` and `StatusBar`.
- [x] Add menu and dialog implementations.
- [x] Build settings and download task examples from public controls and model
  interfaces.
- [x] Verify every public control with lifecycle, interaction, model,
  observation, rendering, and public-header tests.

**Pass criteria.** A general desktop settings and task application can be
built from public modules. Worker-thread model mutations update controls safely,
observation retains every logical revision, and the full Windows Debug and
Release suites pass with the C++11 and C++17 public-header checks.

## Distribution and cross-process interaction

- [x] R6. [Install the CMake package](quick_start.md), relocate it and use
  `find_package` to rebuild the Gallery, the manager and independent consumers.
- [x] R7. Reconstruct a supported window in a [second process](protocol/observation_read_only.md)
  using filtered state, recover from gaps, resume after disconnect, and
  [measure one field change](measurements/r7_read_only.md).
- [x] R8. [Host-authorized clicks and Agent queries](protocol/observation_interaction.md)
  now use the same application callback as local input. The [example](../examples/docs/README.md)
  verifies lost replies, duplicate suppression and a read-only observer.
- [x] R9. [Task Tally](../examples/button_demo.cpp) runs on Windows and
  [Linux X11](../source/main_windows/docs/linux_x11.md) with shared window,
  click, observation and shutdown semantics.

## Windows release review

- [x] Complete the [first review and capability matrix](measurements/windows_release_review.md).
  The initial review identified blocking issues. The following checks cover the fixes.
- [x] [Verify the Windows fixes](measurements/windows_stabilization.md) for synchronous dispatch, child teardown, documentation, nested scrolling and embedded builds. Repeat the installed manager shutdown test.
- [x] Verify application-owned model subscriptions and cancellation using only the installed SDK.
- [x] [Verify native menus, Direct2D custom drawing, package version checks and first paint](measurements/windows_sdk.md).
- [x] [Measure the cost of retaining and reading 200,000 changes](measurements/observation_retention.md).
- [x] [Read history in bounded pages](measurements/observation_pages.md) without losing revisions.
- [x] Bound history reads during [read-only reconnect](protocol/observation_read_only.md) and verify filtered recovery.
- [x] Measure [retained log storage](measurements/observation_storage.md) and [resize exit](measurements/resize_exit.md). Verify reentrant model notifications.
- [x] Connect committed form edits to the [Gallery](../examples/gallery_inputs.hpp) and verify directed input.
- [x] Complete full form integration checks and rebuild the [relocated development SDK](measurements/windows_sdk.md).
- [x] Verify native ComboBox menu selection under repeated input.
- [x] Bind editable item snapshots to menu commands and validate replacement during input.
- [x] Measure [flat Panel painting](../toolchain/panel_probe/README.md) and verify clipping.
- [x] Preserve ComboBox selection by key and keep the caret stable on model feedback.
- [x] Verify [Gallery restart, pacing and active shutdown](measurements/windows_sdk.md). Publish the [control table](controls.md).
- [x] [Edit a selected row](../examples/docs/README.md#edit-a-list-while-a-task-is-running) across background changes and protect unsaved drafts.
- [x] [Stop a binding from a window callback](../source/binding/docs/README.md#stopping-updates-from-a-window-callback) and read model history from a revision offset.
- [x] [Show background windows without requesting activation](measurements/windows_sdk.md#background-windows-and-private-desktop-diagnostics). Check focus, first paint and repeated creation.
- [x] [Add a download by keyboard](../examples/docs/settings_download_demo.md#add-a-task-from-the-keyboard). Check validation, popup dismissal, focus return and duplicate submission.
- [x] [Share the Direct2D factory per window thread](measurements/remote_station.md#direct2d-and-process-resources), keep independent targets and preserve early input during startup.
- [x] Check the optional [task station](../examples/docs/remote_station.md) over mutual TLS on Windows and Linux X11. Verify local, controller and Agent actions, chart updates, revocation and reconnects.
- [x] Reuse a [Windows resource group](../source/main_windows/docs/README.md#d2d1windowresources) for short-lived windows. Measure factory costs and verify independent teardown.
- [x] Run the Gallery and settings examples on X11. Cover keyboard input, clipping, capture, model updates and shutdown under Xvfb.
- [x] [Verify desktop SDKs](measurements/desktop_sdk.md), native drawing, isolated clipboard input, 13 reconstructed types and archives built from relocated installations.
- [ ] Verify the [display measurements](../toolchain/display_check/README.md) with physical input and different display scales. Repeat the remote example between physical computers.

## Independent follow-up work

| Direction | When to start | How to evaluate it |
|---|---|---|
| Linux input methods | A desktop application needs native preedit and candidate selection | Verify composition, focus transfer and cancellation with the target input methods. |
| Layout and optional code generation | Handwritten windows repeat the same structures | Check generated C++ readability and support for handwritten subclasses. |
| Remote custom controls | A control needs more than ordinary properties to reconstruct its view | Compare sample data with drawing commands for the same moving waveform. Measure bytes, latency, and implementation cost. |
| Control gallery and performance reports | A control works independently | Let new users download the example, inspect the implementation, and repeat measurements locally. |

## Measurement guidelines

Record the OS, compiler, build type, hardware, window size, DPI, control count, and steps. Compare idle CPU, private bytes, working set, threads, and handles for the same application with zero, one, and multiple windows. Measure cross-thread call latency separately from time to presentation.

For networking, record both application payload sizes and actual traffic. Include the time interval, update frequency, connection count, and cache state. Use an idle run to isolate fixed costs such as heartbeats. Publish resource and bandwidth claims only when measurements are reproducible.
