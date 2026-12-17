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
3. **Controls own their interaction behavior.** Start with custom Win32 child windows, use Direct2D for drawing, and handle focus, pointer movement, presses, and releases in each control.
4. **Each window has one host.** The machine running the application interprets actions, executes logic, and publishes results. Remote clients may observe or receive permission to act. They stop submitting requests when the host disconnects. The design excludes elections, failover, and replicated execution.
5. **Synchronize window state.** Clients render locally to reduce bandwidth. The protocol excludes screenshot streaming. Agents should be able to identify controls and actions directly.
6. **Start on Windows and expand to other platforms.** Each module declares its public interface under `include/view_ferry/`. Only the behavior specified by that interface must match across platforms. Platforms can choose their own lower-level interfaces and implementations. An optional XAML-like description could generate C++ later.

## The first two modules

[error](../source/error/docs/README.md) defines the shared `ErrorCode` used by every module. It has no platform dependencies and lets callers handle results consistently across modules.

[control](../source/control/docs/README.md) defines the base class for all controls. Buttons and text fields will derive from it. Use concrete controls to decide which behavior belongs in the base class.

[main_windows](../source/main_windows/docs/README.md) manages top-level windows. A caller waiting for a window to close needs to know which window the wait covers and when it returns. Win32 can use its own messages and synchronization primitives. Other platforms can choose their own mechanisms. The window system and renderer are separate choices. The first combination is Win32 and Direct2D.

## Proposed behavior for the first release

The public `MainWindows` header now declares the explicit `construct()`, `destruct()`, `show()`, `close()`, and `join()` lifecycle operations, using the shared `ErrorCode` and a window-specific state enumeration. Their Win32 and Direct2D implementation remains pending. Resource management and concurrent access follow the [coding standards](coding_standards.md). Control attachment signatures and wire formats remain open.

### Threads and window lifetimes

| Operation | Proposed contract |
|---|---|
| Create a window | Distinguish thread startup from readiness. After success, the caller can immediately set the title. On failure, report the cause and reclaim the thread. |
| Call a control on its own UI thread | Execute directly. A click handler reading a field in the same window must never wait on itself. |
| Write synchronously from an application thread | The target window applies the change before returning. Pixels may appear later. An immediate read sees the new value if no other write intervenes. |
| Write concurrently from multiple threads | The window orders execution. Each return confirms that operation alone. Independent calls do not form a transaction. |
| Access window B from a callback in A | Initially, allow asynchronous dispatch or reject synchronous cross-window waits explicitly to avoid circular waits. |
| Close a window | Stop accepting new work. Complete or explicitly cancel accepted synchronous calls. Destroy window resources, exit the message loop, and let the external owner finish cleanup. |
| Wait for exit | Wait only for the specified window. A window thread cannot join itself. Closing a window leaves the application running. |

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
| Who displays the button and dispatches input? | The top-level window manages child windows and their registrations. Detaching a control invalidates its old registration. |
| How does a click find the text field? | Pass a typed reference to the derived button's constructor. If the button only needs the field, pass that field alone. |

Construct and attach all members before enabling interaction in the first example. During shutdown, ensure callbacks have stopped accessing the application object before destroying its members. A typed reference can still dangle. The base destructor runs too late to protect derived members already being destroyed.

Start with explicit detachment. Once it completes, stale messages must never reach a newly attached control. Revisit automatic detachment, moving controls between windows, and full read/write access to unattached controls after the first examples.

### Windows implementation details

- The window runs the message loop, dispatches cross-thread work, and handles shutdown. Control authors describe how input updates state and how to draw that state.
- Use Win32 child windows. Keep native handles, message IDs, and Direct2D resources within the Windows implementation. An explicit extension could expose native features later.
- Separate reconstructible state such as text, enabled status, and layout from device resources such as brushes and font caches. Rebuild graphics resources from current state.
- Complete one working backend, then use a second to identify useful abstractions. Assess each platform's main-thread constraints separately.

## From local state to remote interaction

### Start within one process

Connect an in-memory observer. Give it the full window state at a known revision, then apply subsequent changes in order. Verify that the observer reconstructs the same control tree. This experiment needs no sockets.

Give each attachment a distinct identity. Snapshots capture tree relationships, control types, and shareable properties. Record additions, removals, property changes, and resource references. Keep memory addresses and HWND values out of remote identities.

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
- **Transport and tools.** The encoding, transport, agent protocol, optional generator syntax, and second platform remain open.
