# MainWindows API

**English** · [简体中文](zh/README.md)

`view_ferry::MainWindows` represents one top-level window. Its C++ constructor and destructor only establish and release a safe object shell. Window creation is an explicit `construct()` operation so the caller can receive an error code.

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/main_windows.hpp>`](../include/view_ferry/main_windows.hpp) | `view_ferry` | [`ViewFerry::main_windows`](../CMakeLists.txt) |

## API index

| Category | API | Purpose |
| --- | --- | --- |
| Type | [`MainWindows`](#mainwindows) | Own one top-level window runtime |
| Error | [`ErrorCode`](#errorcode) | Report a failed lifecycle operation |
| State | [`MainWindowsState`](#mainwindowsstate) | Lifecycle values |
| State | [`state()`](#state) | Query the current lifecycle state |
| Lifecycle | [`construct()`](#construct) | Create the UI thread and top-level window |
| Windows | [`D2D1WindowResources`](#d2d1windowresources) | Reuse a Direct2D factory when opening many windows |
| Lifecycle | [`destruct()`](#destruct) | Close the window and release the runtime |
| Controls | [`attach(Control&)`](#attach) | Create a custom child window |
| Controls | [`attach(Control&, Control&)`](#attach) | Create a child under an attached control |
| Controls | [`detach(Control&)`](#detach) | Destroy and unbind a child window |
| Visibility | [`show()`](#show) | Show the window |
| Visibility | [`show_inactive()`](#show_inactive) | Show without requesting activation |
| Visibility | [`hide()`](#hide) | Hide the window and keep its native resources |
| Visibility | [`is_visible(bool&)`](#is_visible) | Query window visibility |
| Title | [`set_title(const std::string&)`](#set_title) | Set the UTF-8 window title |
| Title | [`title(std::string&)`](#title) | Read the UTF-8 window title |
| Geometry | [`set_position(int, int)`](#set_position) | Set the outer top-left position |
| Geometry | [`position(int&, int&)`](#position) | Read the outer top-left position |
| Appearance | [`set_theme()`, `theme()`](#window-theme) | Change or query this window’s resources |
| Geometry | [`set_layout(Control&, const LayoutConstraints&)`](#set_layout) | Resolve and apply a control rectangle on the UI thread |
| Geometry | [`clear_layout(Control&)`](#clear_layout) | Remove the stored layout policy for an attached control |
| Geometry | [`relayout()`](#relayout) | Reapply all stored policies and return the first error |
| Geometry | [`set_size(unsigned int, unsigned int)`](#set_size) | Set the client size |
| Geometry | [`size(unsigned int&, unsigned int&)`](#size) | Read the client size |
| Window | [`close()`](#close) | Request that the window begin closing |
| Window | [`wait_closed()`](#wait_closed) | Wait until the native window has been destroyed |
| Thread | [`join()`](#join) | Wait for the UI thread to finish |
| Observation | [`observation_subscribe()`](#observation) | Capture a snapshot and revision cursor |
| Observation | [`observation_changes()`](#observation) | Read changes after a revision |
| Observation | [`observation_page()`](#observation_page) | Read a bounded page of changes for this window |
| Observation | [`observation_prepare()`](#observation) | Prepare a filtered snapshot or changes for delivery |
| Observation | [`observation_prepare_page()`](#observation_prepare_page) | Prepare one bounded batch and its continuation endpoint |
| Interaction | [`interact()`](#interact) | Query controls, request a click or look up its receipt |

## Usage notes

- A default-constructed object is in the `EMPTY` state and owns no UI thread or native window.
- Call `construct()` once before `show()`, `close()`, or `join()`. The call blocks until the UI thread reports window creation success or failure.
- `construct()` may be retried after a failed construction has returned to `EMPTY`. It returns `ALREADY_CONSTRUCTED` when called for an active or stopped runtime.
- `destruct()` is idempotent. It destroys the native window, stops the message loop, joins the UI thread, and releases its internal state. The C++ destructor performs the same cleanup without returning an error.
- `close()` returns success after destroying the native window and detaching its children. The loop continues handling state queries and cleanup requests. Call `destruct()` to stop the loop and release the runtime.
- Use `wait_closed()` to wait for child destruction callbacks and detachment. The runtime continues running until `destruct()`.
- Serialize `construct()`, `destruct()` and object destruction on the application side. Stop producers and let all other callers, including waiters, finish before releasing the runtime.
- On Windows a private message-only window services synchronous requests during native menus, moves and resizing. Each wake takes one queued request. The dispatcher stays alive after the visible window closes. Pending requests receive a result or a cancellation if the pump exits.
- Enable the [Linux X11 backend](linux_x11.md) with `-DVIEW_FERRY_X11=ON`.
  A portable build without a native backend or an X11 build with no display
  returns `WINDOW_CREATION_FAILED` from `construct()`. The object remains
  `EMPTY` and operations requiring a window return `NOT_CONSTRUCTED`.
- Title reads and writes use UTF-8 strings and return after the UI thread applies the operation. The input string is copied before dispatch.
- On Windows, position uses the active Win32 screen coordinate space for the outer window. Size uses the active backend's client-area units and rejects zero or values greater than `INT_MAX`. The backend does not silently rescale an existing placement when a window moves between monitors.
- The class is non-copyable and non-movable. Keep the object at a stable address while it is constructed.

## API reference

### `MainWindows`

```cpp
#include <string>
#include <view_ferry/control.hpp>
#include <view_ferry/error.hpp>
#include <view_ferry/layout.hpp>
#include <view_ferry/observation_interaction.hpp>
#include <view_ferry/observation_transport.hpp>

namespace view_ferry {
    enum class MainWindowsState : unsigned int;
    class MainWindows;
}  // namespace view_ferry

class view_ferry::MainWindows {
public:
    MainWindows() noexcept;
    ~MainWindows() noexcept;

    ErrorCode construct() noexcept;
    ErrorCode destruct() noexcept;
    ErrorCode attach(Control& control) noexcept;
    ErrorCode attach(Control& control, Control& parent) noexcept;
    ErrorCode detach(Control& control) noexcept;
    ErrorCode show() noexcept;
    ErrorCode show_inactive() noexcept;
    ErrorCode hide() noexcept;
    ErrorCode is_visible(bool& visible) const noexcept;
    ErrorCode set_title(const std::string& title) noexcept;
    ErrorCode title(std::string& result) const noexcept;
    ErrorCode set_position(int x, int y) noexcept;
    ErrorCode position(int& x, int& y) const noexcept;
    ErrorCode set_layout(Control& control,
                        const LayoutConstraints& constraints) noexcept;
    ErrorCode clear_layout(Control& control) noexcept;
    ErrorCode relayout() noexcept;
    ErrorCode set_theme(const Theme& theme) noexcept;
    ErrorCode theme(Theme& result) const noexcept;
    ErrorCode set_size(unsigned int width, unsigned int height) noexcept;
    ErrorCode size(unsigned int& width, unsigned int& height) const noexcept;
    ErrorCode close() noexcept;
    ErrorCode wait_closed() const noexcept;
    ErrorCode join() noexcept;
    ErrorCode observation_snapshot(ObservationSnapshot& result) const noexcept;
    ErrorCode observation_subscribe(
        ObservationSnapshot& result,
        ObservationRevision& cursor) const noexcept;
    ErrorCode observation_changes(
        ObservationRevision after,
        std::vector<ObservationChange>& result) const noexcept;
    ErrorCode observation_page(ObservationCursor after, std::size_t limit,
                               ObservationPage& result,
                               ObservationRevision through = 0) const noexcept;
    ErrorCode observation_prepare(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
        ObservationTransportBatch& batch,
        ObservationSessionDecisionResult& decision) const noexcept;
    ErrorCode observation_prepare_page(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
        ObservationTransportPage& result,
        ObservationRevision through = 0) const noexcept;
    ErrorCode interact(const InteractionAccess& access,
                       const InteractionRequest& request,
                       InteractionResult& result) noexcept;
    MainWindowsState state() const noexcept;
};
```

All lifecycle functions are `noexcept` and return an explicit result. The public header does not expose Win32, Direct2D, thread handles, or event handles.

### `ErrorCode`

`ErrorCode` is defined in the shared [`<view_ferry/error.hpp>`](../../error/include/view_ferry/error.hpp) header. All modules use this enum for recoverable operation results.

| Value | Meaning |
| --- | --- |
| `SUCCESS` | The requested operation completed successfully. |
| `ALREADY_CONSTRUCTED` | `construct()` was called while a runtime already exists. |
| `NOT_CONSTRUCTED` | The operation requires a constructed runtime. |
| `INVALID_STATE` | The operation is incompatible with the current lifecycle state. |
| `OUT_OF_MEMORY` | Required allocation failed. |
| `THREAD_START_FAILED` | The UI thread could not start. |
| `WINDOW_CLASS_REGISTRATION_FAILED` | The Win32 window class could not be registered. |
| `WINDOW_CREATION_FAILED` | The top-level window could not be created. |
| `WINDOW_OPERATION_FAILED` | The UI thread could not apply the request. |
| `WINDOW_CLOSING` | The runtime is closing and does not accept this request. |
| `SELF_JOIN` | The calling thread is the window's UI thread. |
| `THREAD_JOIN_FAILED` | Waiting for the UI thread failed. |
| `DESTRUCTION_FAILED` | Cleanup could not complete synchronously. |

### `MainWindowsState`

```text
EMPTY -> CONSTRUCTING -> READY -> CLOSING -> DESTRUCTING -> STOPPED
                    \-> FAILED -> EMPTY
```

`EMPTY` is the initial state. `CONSTRUCTING` covers thread startup and native window creation. `READY` means that the window thread and native window are ready for lifecycle operations. `CLOSING` starts when closure begins and persists after native teardown. The loop can still process state queries and cleanup requests. `STOPPED` means that the UI thread has exited. A failed construction releases partial resources before returning to `EMPTY`.

### `state()`

Returns `EMPTY` without a runtime. Otherwise this synchronous query returns the state observed by the UI thread. A dispatch error maps to `FAILED`, including a rejected call from another window's UI thread. This convenience query loses the underlying error code. Check the result of the operation itself for diagnostics. Use `wait_closed()` to establish that child cleanup is complete.

### `construct()`

Starts the UI thread and waits for it to create the native window and its dispatcher. The startup result is delivered on success and failure. A successful window starts hidden in `READY`.

### `D2D1WindowResources`

Ordinary `construct()` creates a private single-threaded factory on first
paint. For a process that repeatedly opens and closes short-lived windows,
keep one [resource group](../include/view_ferry/d2d1_window_resources.hpp)
for the batch. Call `construct_window` in place of `window.construct()`.

```cpp
#include <view_ferry/d2d1_window_resources.hpp>

view_ferry::ErrorCode open_window(
    view_ferry::D2D1WindowResources& resources,
    view_ferry::MainWindows& window) noexcept {
    return resources.construct_window(window);
}
```

A group creates a multithreaded factory on the first construction request.
Different windows may start concurrently. Each keeps its UI thread and
its own reference until native teardown. Controls retain separate render
targets. A failed window creation can be retried with the same group. The
usual lifecycle rules still apply to each individual window.

`reset()` drops the cached reference, including after a failed startup.
It can run concurrently with construction. A construction that already
acquired a reference can finish with the previous factory. Destruction
releases the cache too. Finish calls on the group before destroying it.
Existing windows can outlive the group and can still recreate their targets.

A group keeps graphics resources alive between windows. Direct2D
[serializes calls to a shared factory and its resources](https://learn.microsoft.com/en-us/windows/win32/direct2d/multi-threaded-direct2d-apps).
Keep independent factories for windows that need concurrent drawing throughput.

### `destruct()`

Requests closure, joins the UI thread and releases the runtime. Repeating it on an `EMPTY` object returns `SUCCESS`. Call from an application thread outside window callbacks. The owning UI thread gets `SELF_JOIN` and another window's UI thread gets `INVALID_STATE`.

During a reentrant control callback, explicit teardown can return `INVALID_STATE`. On Windows this also dismisses an active menu. Keep the controls alive and retry after the callback unwinds. If the C++ owner leaves scope with a native popup open, Windows defers native teardown until the callback returns and joins the thread before releasing storage. Declare borrowed controls before the window or explicitly complete teardown first.

### `attach()`

`attach(Control&)` creates a custom child directly under the top-level window on the window's UI thread and waits for [Control](../../control/docs/README.md) to finish `on_create()`. `attach(Control&, Control&)` creates the child under an already attached parent control. The parent must be attached to the same MainWindows instance before the call. The application retains ownership. Duplicate attachment returns `INVALID_STATE`. If the callback fails, the framework destroys the child and returns the callback error.

If the window cannot allocate the initial observation data, `attach()` returns
`OUT_OF_MEMORY` and releases the native child. The application can retry
attachment with the same control.

### `detach()`

`detach(Control&)` destroys and unbinds the child on its owner UI thread. A control with attached children cannot be detached until those children are detached. After success the same control can be attached to another window. Closing the top-level parent also detaches its children. Wait for all callers and callbacks to finish before destroying the control object.

Both operations return `NOT_CONSTRUCTED` before construction and `WINDOW_CLOSING` after closure until the runtime is released. Synchronous submissions from another window's UI thread, nested attachment or detachment in control callbacks, and detachment from the wrong parent return `INVALID_STATE`.

### `show()`

A new window starts hidden. `show()` and `hide()` use the same visibility command and return after the UI thread applies it. Pixels may appear later. On Windows, `show()` refreshes the exposed window background and lets the message loop paint the child controls. The caller can return while a child is still drawing. Do not use `show()` to wait for the first frame or release resources that a painter needs.

### `show_inactive()`

Use `show_inactive()` to display a background task or a preview without
asking the desktop to move focus to it. The call uses the same window thread
and lifetime rules as `show()`. It does not deactivate an already active
window or block later user interaction. A visible window may be behind others.

On Windows, [SetWindowPos](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowpos)
shows the window with `SWP_NOACTIVATE` and leaves the stacking order unchanged.
On X11, the backend sends the [initial focus hint](https://specifications.freedesktop.org/wm/latest/ar01s05.html)
before mapping a hidden window. The window manager decides whether to honor it.
A later `hide()` followed by `show()` uses the regular display policy.

### `hide()`

Hides the native window and keeps it in `READY`. Calling `show()` again displays the same window. Calling `close()` destroys it. On Windows, hiding the window clears the keyboard focus of any child that still holds it.

### `is_visible()`

Queries the native visibility flag on the UI thread. The call writes `visible` on success and leaves it unchanged on failure. A window covered by another window can still report itself as visible.

All three operations require `READY`. They return `NOT_CONSTRUCTED` before construction and `WINDOW_CLOSING` after closure until the runtime is released.

### `set_title()`

Copies a valid UTF-8 title, converts it for the active backend, and applies it on the window's UI thread. It returns after the native title has been set. Invalid UTF-8 returns `INVALID_ARGUMENT`.

### `title()`

Reads the current native title on the window's UI thread and writes it to `result` as UTF-8. The output remains unchanged when the operation fails.

### `close()`

Requests closure on the owner thread. A reentrant request during a control callback returns `INVALID_STATE` and dismisses an active Windows menu. Retry after the callback returns. A successful close detaches children. The loop remains available for queries and `destruct()`.

### `wait_closed()`

Multiple workers can wait while a user or `close()` closes the window. `SUCCESS` means all child `on_destroy()` callbacks have returned and their controls have detached. Windows signals at the parent's `WM_NCDESTROY`. Keep control objects alive until any independent callers have also finished. The call returns `NOT_CONSTRUCTED` without a runtime and `SELF_JOIN` on the owning UI thread. Let all waiters return before calling `destruct()`.

### `set_position()`

Sets the outer window's top-left corner in the active Win32 screen coordinate space. Negative coordinates are valid on a virtual desktop. The current outer size is preserved. The operation is synchronous with the UI thread.

### `position()`

Reads the outer window's top-left corner in the active Win32 screen coordinate space. Output references remain unchanged when the operation fails.


### Window theme

`set_theme(const Theme&)` replaces the current window's theme and arranges
its descendants. `theme(Theme&)` copies the current value. Both run on the
window thread and return `NOT_CONSTRUCTED` before construction. Windows
start with the light palette. See the [theme reference](../../control/docs/theme.md)
for colors, fonts, spacing, radius and hover timing.

A dimension set to `layout_content()` uses the child's `measure()` result.
Changes to measured labels request a coalesced layout pass. Call `relayout()`
when you need the new geometry synchronously.

### `set_layout()`

`set_layout(Control&, const LayoutConstraints&)` resolves the constraints against the top-level client rectangle for a root control, or the client rectangle of its attached parent for a nested control. The calculation and the two geometry updates run on the owning UI thread. A successful call stores the constraints for that attachment. Later changes to the top-level or parent control client rectangle automatically resolve and apply the stored constraints on the owning UI thread. Invalid constraints, a zero result, an unattached control, or a closing window return an error and do not store a layout policy. The direct `set_position()` and `set_size()` APIs remain available for callers that want explicit geometry. Automatic reflow currently reports no separate layout event. Geometry property changes remain observable through the existing `x`, `y`, `width`, and `height` changes.

### `clear_layout()`

`clear_layout(Control&)` removes the stored policy for an attached control without changing its current rectangle. Future direct geometry requests remain in place when the top-level or parent client rectangle changes. The control must be attached to this `MainWindows` instance.

### `relayout()`

`relayout()` reapplies stored policies in attachment order on the owning UI thread. Parent controls are processed before their descendants as native resize notifications recursively reflow each child level. The call returns the first error observed. A control whose policy cannot resolve keeps its previous rectangle, while other stored policies still receive their turn. Automatic reflow on a native resize uses the same order, but its error is not delivered through the resize message.

### `set_size()`

Sets the client area size in the active backend's client-area units. The backend adds the native frame and caption dimensions before calling Win32. Zero dimensions and values above `INT_MAX` return `INVALID_ARGUMENT`. Applications that need a physical-pixel policy should establish their process DPI policy before constructing windows. When Windows sends `WM_DPICHANGED`, the backend rebuilds child Direct2D targets and reapplies stored layout constraints without silently rescaling the public coordinate values.

### `size()`

Reads the client area size in pixels. Output references remain unchanged when the operation fails.

### `join()`

Waits for UI thread exit and returns `SELF_JOIN` on that thread. Ordinary `close()` leaves the loop running, so `join()` after `close()` alone can block indefinitely. Use `wait_closed()` for window closure. The normal shutdown path calls `destruct()`, which joins internally.

### Observation

Include [`<view_ferry/observation_transport.hpp>`](../../observation/include/view_ferry/observation_transport.hpp)
for `observation_prepare()` and `observation_prepare_page()`. Both use the same
serialized window thread as the local queries so the snapshot and subsequent
revisions follow native control updates. Preparing a batch can allocate and
encode frames. Deliver the resulting frames from the transport thread after
the call returns. The method performs no pipe or socket I/O and invokes no
application callbacks.

Use a fresh snapshot when the sharing policy changes. With a fixed policy,
the viewer can resume at its last applied window and revision. If filtering
would omit part of the requested revision sequence, the batch contains a new
filtered snapshot. A rejected hello returns `SUCCESS` with a
`REJECTED` decision and no frames. On an `ErrorCode` failure the caller's
batch and decision stay unchanged.

`observation_snapshot()` and `observation_changes()` expose the in-process observation model for this window. They run on the owning UI thread and return after the requested state has been copied. A successfully attached control receives a host-assigned identity. Its type is the value returned by `Control::observation_type()`, which defaults to `"control"`. The built-in Button and TextEdit controls report `"button"` and `"text_edit"`.

`observation_subscribe()` captures the logical tree and its revision cursor on the same serialized UI command path. Call `observation_changes(cursor, result)` afterward to receive every retained change with a greater revision. The host retains the history during the runtime, so changes that occur between the baseline and the follow-up query are not lost. Applying the returned action or property records on an observer never invokes the application callback.

The first attachment starts at revision one. Explicit detachment and destruction caused by closing the window publish a `REMOVE` change. `observation_changes(after, result)` returns every retained change with a revision greater than `after`, in order. Passing a revision greater than the current revision returns `INVALID_ARGUMENT`. The result remains unchanged when the call fails. The current implementation keeps the complete in-memory history until the `MainWindows` runtime is destructed.

Observation data contains logical identities, control types, and the basic `x`, `y`, `width`, `height`, `visible`, and `enabled` properties. These properties are initialized on attachment and updated by the corresponding Control operations. Built-in Button and TextEdit controls also publish their current UTF-8 value as the `text` property, both when they are attached and when their value changes through a public request or local editing path. A completed Button activation publishes the stable `click` action before its application callback runs, so a callback-produced property change receives a later revision. It does not contain pointers, HWND values, device resources, or application callbacks. Each ObservationHost receives a process-wide non-zero window identity, and separate MainWindows instances therefore produce distinguishable snapshots.

### `observation_page()`

Start with `ObservationCursor{snapshot.window, snapshot.revision}` to read
changes made after a snapshot. The first call with `through == 0` captures the
current revision on the window's UI thread. The returned page contains at most
`limit` revisions in increasing order from the interval `(after.revision, through]`.
Read `page.next` as the last returned cursor and `page.through` as the fixed
end of the interval. Pass both to the next call while `page.has_more()` is
true. New writes remain available for a subsequent read with `through == 0`.
An empty page has `next.revision == through` and no further page for that interval.

A zero limit, missing window identity, future revision, or end earlier than
the cursor returns `INVALID_ARGUMENT`. A nonzero identity from a different
window lifetime returns `INVALID_STATE`, including an old cursor after
reconstructing the same `MainWindows` object. A failed call leaves the entire
output page unchanged. The native window may be closed while the runtime
still accepts observation queries, so you can read its final `REMOVE` records.
An unconstructed runtime returns `NOT_CONSTRUCTED`. When dispatcher shutdown
prevents the query from completing, the call returns `WINDOW_CLOSING`.
The page limit bounds the returned copy. History is retained for the runtime's
lifetime.

### `observation_prepare_page()`

Use `observation_prepare_page(hello, policy, result)` to prepare a filtered
snapshot or the next bounded batch of encoded changes. Each `CHANGES` batch
contains at most 1,024 frames and 64 MiB of complete encoded frames. The call
runs on the window's UI thread. Keep `hello` and `policy` unchanged until it
returns. Send the frames afterward and advance the resume cursor only after
the viewer has applied them.

A zero `through` captures the latest revision as the catch-up endpoint.
`result.decision.revision` is the end of this batch. When
`result.has_more()` is true, set the next hello's `last_window` and
`last_revision` from the decision for the applied batch and pass
`result.through` with the same policy. Once that interval is complete,
use a zero `through` to begin another catch-up. A hidden change or a structural
change that cannot safely be sent with the policy produces a filtered snapshot
at the current revision and ends the interval there. Use a fresh snapshot
when the sharing policy changes.

A nonzero `through` earlier than the acknowledged revision or later than the
host's current revision returns `INVALID_ARGUMENT`. A rejected hello returns
`SUCCESS` with a `REJECTED` decision and no frames. An unconstructed runtime
returns `NOT_CONSTRUCTED`. Dispatcher shutdown can return `WINDOW_CLOSING`.
Observation reads remain available after native window closure while the
runtime accepts commands. Failed calls leave `result` unchanged. The existing `observation_prepare()` API remains available
for a single batch.

### `interact()`

`interact(access, request, result)` synchronously processes a query, click or
receipt lookup on the window thread. The host supplies trusted `InteractionAccess`
on every call. Keep both borrowed inputs alive and unchanged until return.
Workers wait. The owner pumps its queue. Synchronous calls from a different
window's UI thread return `INVALID_STATE`.

`InteractionAccess::clicks_enabled` can point to a host-owned
`std::atomic<bool>`. Keep the pointer fixed and its target alive until
the call returns. The window thread reads the switch at admission, so a
queued request observes revocation. When false, queries still return the
filtered tree with no click targets. Invocations and receipt lookups return
`DENIED`. A null pointer keeps the existing static grants. Revocation leaves
a callback already admitted to execution alone. The switch stays off the wire.

`SUCCESS` means a result is available. Inspect `result.status` for a snapshot,
completed action, unconfirmed outcome or refusal. Errors leave `result` unchanged.
These include `NOT_CONSTRUCTED`, `WINDOW_CLOSING`, `INVALID_ARGUMENT` for an
invalid selection, `OUT_OF_MEMORY` and `WINDOW_OPERATION_FAILED` for a failed
post. Stop accepting work and let callers finish before runtime destruction.

The window resolves the actual button by attachment ID. The callback runs
without an observation lock. A nested duplicate sees `PENDING`. Wait for the
callback to return before closing the window or detaching directly. See the
[protocol and example](../../../docs/protocol/observation_interaction.md)
and [integration test](../test/interaction.cpp).

## Example

```cpp
#include <view_ferry/main_windows.hpp>

int main() {
    view_ferry::MainWindows window;
    if (window.construct() != view_ferry::ErrorCode::SUCCESS) {
        return 1;
    }
    if (window.show() != view_ferry::ErrorCode::SUCCESS) {
        return 1;
    }
    return window.destruct() == view_ferry::ErrorCode::SUCCESS ? 0 : 1;
}
```

The C++ destructor still closes the window if an early return occurs after successful construction. Production code should record or handle the error returned by `close()` when it needs to distinguish an accepted close request from a rejected one.
