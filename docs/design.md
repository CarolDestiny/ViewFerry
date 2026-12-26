# ViewFerry design notes

**English** · [简体中文](zh/design.md)

[Project home](../README.md) · [Roadmap](plan.md)

## One window, three ways to act

Consider a window with a text field, a button, and a result line. The user enters “你好世界” (“Hello, world”) and clicks the button. The derived button reads the field, updates the result line, and prints the text to the host console. The developer writes this logic once.

| Participant | What the host receives | Who runs the callback | Observable result |
|---|---|---|---|
| Local user | A click recognized by the control | The window's UI thread | Local result line and console output |
| Read-only client | A subscription request | No click callback | Shared window state and subsequent changes |
| Interactive client | A click request for a specific button | The same window's UI thread on the host | Action outcome and host-confirmed state changes |
| Agent | A request to invoke an authorized action | The host | Permitted fields, outcomes, and changes |

A second genuine click should run the callback again even if the result text stays the same. This distinction between **actions** and **state** matters. A client can coalesce consecutive progress values while preserving both clicks. Receiving an updated result line must never trigger the host callback again.

## Decisions

1. **The application controls execution.** On Windows, any application thread can initiate window creation. Each top-level window has its own thread and Win32 message loop. Child controls use their window's thread. The caller decides when to wait for a window to close.
2. **C++ is a first-class interface.** Windows and controls can be member objects. Subclasses define behavior. Application threads call control methods directly, and the library handles dispatch and waiting. We want to retain the prototype's synchronous write semantics.
3. **Controls own their interaction behavior.** Start with custom Win32 child windows. Controls draw through `DrawingContext` and handle focus, pointer movement, presses and releases.
4. **Each window has one host.** The machine running the application interprets actions, executes logic, and publishes results. Remote clients may observe or receive permission to act. They stop submitting requests when the host disconnects. The design excludes elections, failover, and replicated execution.
5. **Synchronize window state.** Clients render locally to reduce bandwidth. The protocol excludes screenshot streaming. Agents should be able to identify controls and actions directly.
6. **Start on Windows and expand to other platforms.** Given the same logical inputs, scale and resources, layout, text metrics, hit testing, geometry, clipping and draw order must agree. Backends may choose different rasterizers and acceleration strategies. Visual tests allow bounded feature-specific variation only in designated regions, not arbitrary differences or a requirement for byte identity. An optional XAML-like description could generate C++ later.

## Core modules

[error](../source/error/docs/README.md) defines the shared `ErrorCode` used by every module. It has no platform dependencies and lets callers handle results consistently across modules.

[drawing](../source/drawing/docs/README.md) defines drawing semantics and visual acceptance criteria. Only CPU reference regressions require identical bytes.

[control](../source/control/docs/README.md) defines common child-window behavior. [button](../source/button/docs/README.md) builds a semantic click on top of it while keeping its native appearance private to the platform backend.

[main_windows](../source/main_windows/docs/README.md) manages top-level windows. A caller waiting for a window to close needs to know which window the wait covers and when it returns. Win32 can use its own messages and synchronization primitives. Other platforms can choose their own mechanisms. The window system and pixel presenter are separate choices. The Windows backend uses direct Direct2D rendering for built-in controls, while the CPU renderer remains a deterministic reference and fallback path for custom drawing. Windows applications can derive a [D2D1Control](../source/control/docs/d2d1_control.md) for native custom drawing. The layout system stores platform-independent constraints per attachment, reapplies them after parent client-size changes, and exposes an explicit `relayout()` check for callers that need an error result.

[observation](../source/observation/docs/README.md) provides the platform-independent in-process state model. `MainWindows` assigns a process-wide window identity and an identity to each successful control attachment, then exposes a snapshot plus retained ordered changes. The first integration publishes logical control types, attachment lifecycle, and basic geometry, visibility and enabled properties. Built-in Button and TextEdit controls now also publish their committed UTF-8 `text` values, and Button activation records the `click` action before the callback's resulting state changes. The [local read-only protocol](protocol/observation_read_only.md) now carries filtered state to a second process. Network delivery and interaction remain follow-up work.

## Proposed behavior for the first release

The Win32 message loop in `MainWindows` handles window lifecycle, attachment and detachment requests. Resource management and concurrent access follow the [coding standards](coding_standards.md).

### Threads and window lifetimes

| Operation | Proposed contract |
|---|---|
| Create a window | Start the UI thread and establish its Win32 message queue first. Queue a `NEED_CREATE_WINDOW` request and return only after that request creates the native window or reports an error. |
| Call a control on its own UI thread | Still enqueue the request. The UI thread may pump the queue while synchronously waiting for a completion, so every caller follows the same dispatch path. |
| Read or write state | Queue the query or update on the owning window thread. The result is returned after that message has been handled. |
| Write concurrently from multiple threads | The window orders requests in its queue. Each return confirms that operation alone. Independent calls do not form a transaction. |
| Access window B from a callback in A | Initially, allow asynchronous dispatch or reject synchronous cross-window waits explicitly to avoid circular waits. |
| Close a window | Queue a close request and destroy the native window. Keep the UI message loop alive so it can process state and control requests. |
| Destroy a runtime | Queue destruction of controls and the native window, then queue loop termination. `join()` waits after the destruction request has been accepted. |
| Wait for exit | Wait only for the specified window thread. A window thread cannot join itself. |

The prototype used Win32 events for completion notifications. Callers need to know when a change takes effect, how failures surface, and whether shutdown releases waiters. Initially, callbacks run on the UI thread. The application schedules expensive work separately.

### Error delivery and diagnostic logging

Library functions use `noexcept` and report recoverable failures with error codes as described in the [coding standards](coding_standards.md). Consider two workers updating the same window. One update completes and shutdown cancels the other. Each caller needs its own outcome, even with logging disabled. The exact error type and its mapping from platform errors remain open.

For diagnostics, the following is a proposal inspired by Qt's [QDebug](https://doc.qt.io/qt-6/qdebug.html), [logging categories](https://doc.qt.io/qt-6/qloggingcategory.html), and [message handler](https://doc.qt.io/qt-6/qtlogging.html). It introduces no Qt dependency.

- Let developers compose a message with `<<`. Filter by category and severity before formatting. Start with window lifetime, dispatch, and rendering.
- For cross-thread work, attach a request ID, window ID, caller and UI thread IDs, and the error code when available. Omit control text by default.
- Let the application supply a handler that accepts concurrent calls. Invoke it outside internal locks and guard against recursive logging. A diagnostic failure must never change the operation's outcome or keep a caller waiting.

### Controls and application objects

The old prototype passed application context to a button through `setTop(this)`. The button used it to reach a text field in the same UI object. Separating three responsibilities lets us remove the public `void*` cast.

| Question | Initial proposal |
|---|---|
| Who owns the button? | An application object may hold the button as a member. Attaching it to a window leaves destruction with its owner. |
| Who displays the button and dispatches input? | The top-level window manages child windows and their registrations. A control may be attached under an already attached control. Detaching a parent requires its children to be detached first. |
| How does a click find the text field? | Pass a typed reference to the derived button's constructor. If the button only needs the field, pass that field alone. |

Construct and attach all members before enabling interaction in the first example. During shutdown, ensure callbacks have stopped accessing the application object before destroying its members. A typed reference can still dangle. The base destructor runs too late to protect derived members already being destroyed.

Start with explicit detachment. Once it completes, stale messages must never reach a newly attached control. A `Control` owns its logical state and follows RAII independently of its native window resources. Moving a control from window A to window B queues detachment and recreation on the two owning window threads; the control's logical state remains unchanged. Revisit automatic detachment and full read/write access to unattached controls after the first examples.

### Layout contract

The [layout module](../source/layout/docs/README.md) resolves anchors, dimensions, percentages, margins, alignment and bounds. The caller determines the available width and asks `Control::measure` for the content height. A failed resolution leaves the output rectangle unchanged.

[Panel](../source/panel/docs/README.md) arranges rows, columns and grids, with a breakpoint for stacking. [ScrollView](../source/scroll_view/docs/README.md) measures a long page at its viewport width. A parent exposes its new size before native resize callbacks run. During measurement and arrangement, control calls on the same UI thread execute directly. The tree stays fixed for the pass.

Each window owns its [theme](../source/control/docs/theme.md). Built-in controls use the palette and metrics directly on native targets. Custom painters can query the same value. Hover transitions use elapsed time and release their timer when finished.

`MainWindows::set_layout()` evaluates this contract on the owning UI thread and stores the successful constraints for the current attachment. A top-level or nested parent resize reapplies stored policies. `clear_layout()` returns the control to manual geometry. `relayout()` traverses policies in parent-first attachment order and returns the first error while continuing to process the remaining policies. This makes the layout values suitable for a future state snapshot. Native window handles, device resources, and renderer-specific measurements remain outside the shareable layout state.

### Text editing contract

The first text editing control will expose a small value contract before it exposes editing mechanics.

```cpp
ErrorCode set_text(const std::string& text) noexcept;
ErrorCode text(std::string& result) const noexcept;
```

- The control owns its UTF-8 value. `set_text()` copies the input and completes synchronously on the owning window thread after attachment.
- A valid value can be assigned before attachment. The logical value survives attachment, detachment, and recreation of the native child window.
- Invalid UTF-8 returns `INVALID_ARGUMENT` and leaves the previous value unchanged. Allocation failures return `OUT_OF_MEMORY`. Empty text is valid.
- `text()` leaves its output argument unchanged on failure. A successful read returns the value that was current when the request ran on the owning window thread.
- A user edit is an action that may produce a value change. It must not invoke application callbacks merely because a remote observer replayed the resulting value.
- Caret position, selection, scrolling, input-method composition, and undo history are separate state. They will receive explicit contracts after value ownership and cross-thread ordering are tested.

This keeps application code independent of the native edit control and leaves room for a custom Direct2D presentation. It also gives remote synchronization a stable value field before focus and editing details are shared.

### Windows implementation details

- The window runs the message loop, dispatches cross-thread work, and handles shutdown. Control authors describe how input updates state and how to draw that state.
- Use Win32 child windows. Keep native handles, message IDs, and platform rendering resources within the Windows implementation. Windows-specific extensions expose borrowed resources only for the callback that needs them.
- Separate reconstructible state such as text, enabled status, and layout from device resources such as brushes and font caches. Rebuild graphics resources from current state.
- Complete one working backend, then use a second to identify useful abstractions. Assess each platform's main-thread constraints separately.

### Rendering paths

The Windows backend selects the rendering path per control.

- The default style is implemented by the Win32 + Direct2D backend. Built-in
  controls draw directly into their native Direct2D target and keep the
  default-style implementation out of the public semantic layer.
- A [D2D1Control](../source/control/docs/d2d1_control.md) draws directly into
  the borrowed target. Its callback gets a theme snapshot and a generation
  number for resource caches. The built-in painters stay independent.
- [Control::on_draw](../source/control/docs/README.md#callbacks) uses a CPU
  surface and a bitmap upload. `DrawingContext` and `DrawingSurface` also
  support deterministic tests and portable rendering.
- A small decoration on a default control should be composed as another
  control or an overlay so the default control keeps its direct path.

During the native Win32 move or size loop, Direct2D HWND targets switch to
immediate presentation while drawing. Each target switches back on its
next paint after the loop. [Exiting a drag](measurements/resize_exit.md)
leaves existing damage alone. This avoids serial presentation waits across
many child windows. The parent handles its own
uncovered background, while a child invalidates itself after a size change.
The resize path avoids forcing an erase and a full descendant repaint for
controls whose geometry did not change.

Each child target requests retained contents in both presentation modes.
The first frame after creation, resize or recovery restores the entire client.
Later frames clear and draw under one dirty clip. A DPI reset requested during
a draw callback waits until painting finishes. The [R3 comparison](measurements/r3_presentation.md)
covers independent and batched presentation.
Unchanged frames do not call `ID2D1HwndRenderTarget::Resize()`. Solid brushes,
DirectWrite formats, and image bitmaps are rebuilt only when their target or
logical input changes. `WM_DPICHANGED` invalidates these device resources and
reapplies stored layout constraints while keeping the documented coordinate
policy explicit.

## From local state to remote interaction

### Start within one process

Connect an in-memory observer. Give it the full window state at a known revision, then apply subsequent changes in order. Verify that the observer reconstructs the same control tree. This experiment needs no sockets.

Give each attachment a distinct identity. Snapshots capture tree relationships, control types, and shareable properties. Record additions, removals, property changes, and resource references. Keep memory addresses and HWND values out of remote identities.

The first observation contract uses a host-assigned 64-bit attachment identity and a monotonic 64-bit window revision. The first remote session boundary is defined in the [observation session document](protocol/observation_session.md). It keeps the host authoritative, starts with read-only viewers, and recovers a reconnecting viewer with either retained changes or a fresh snapshot. The transport adapter boundary now has a small in-memory frame-delivery seam, while socket selection remains open.

- An attachment receives its identity when it is attached to a window. The host does not reuse that identity during the lifetime of the process, even if the control is detached and another control takes its place.
- A snapshot contains the window identity, its revision, each control identity, parent identity, control type, and explicitly shareable properties. It excludes pointers, HWND values, device resources, and private application fields.
- A state change carries the revision at which the host committed it, the target control identity, a change kind, and the changed property data. Addition and removal records include the relevant tree relationship. User actions are recorded separately from the value changes they produce.
- Subscription setup runs on the host's serialized window command path. The host captures a snapshot at revision `R`, registers the observer, and then sends every change with a revision greater than `R`. Changes that occur during setup are queued before the subscription is reported ready.
- An observer applies only the next expected revision. A missing revision, a host restart, or an unknown control identity requires a fresh snapshot. A repeated revision is ignored after the first accepted application.
- Replaying a snapshot or a property change updates observer state only. It never calls the host application callback, emits a second user action, or reuses a native window handle.

The first in-process integration now assigns attachment identities through `MainWindows` and publishes add and remove changes on its serialized UI command path. This contract remains an internal design target for the first in-memory observer. The initial frame boundary is documented in [the observation wire envelope](protocol/observation_wire.md). It keeps revision ordering and logical values explicit while leaving compression, authentication, and transport selection to a later layer. `ObservationTransportConnection` validates and delivers complete frames without selecting that transport.

### Connect remote clients

1. The host publishes a snapshot at a known revision and streams all changes after it, including changes that occur during connection.
2. Clients apply consecutive revisions only. After a gap or a host restart, fetch a new snapshot. A slow client may discard stale queued updates and resynchronize.
3. An interactive client sends a target, an action, and arguments. The host checks session permissions, target validity, and current action availability before dispatching to the window.
4. The host returns the action outcome separately from visible state changes. Initially, never automatically retry a side effect with an unknown outcome. Read-only connections cannot trigger application actions.

Start with controls both sides understand. A name alone cannot reproduce custom C++ drawing code such as a waveform. Later, compare sending samples for local drawing with sending reusable drawing commands. The first version should visibly identify unsupported controls.

### What an agent can see

Expose names, roles, availability, and allowed actions from the same window model. Start with queries, reading results, and invoking a button. The host checks every operation and hides sensitive fields by default. The agent needs neither C++ object pointers nor an arbitrary code execution interface.

## Open questions by stage

- **Local controls.** How should detachment interact with destruction? May a callback destroy its own control? Which error codes let callers decide whether to retry, cancel, or release resources?
- **Remote interaction.** Should focus, selection, scrolling, and window dimensions be shared or independent? The first demo can share only text, results, and button state.
- **Transport and tools.** Cross-machine transport, external Agent integration and optional generator syntax remain open. The [Linux X11 backend](../source/main_windows/docs/linux_x11.md) is the second native implementation.
