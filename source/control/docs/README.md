# Control API

**English** · [简体中文](zh/README.md)

`view_ferry::Control` is the base class for custom child-window controls. Each attached control owns a Win32 child window and window procedure on the UI thread of its parent `MainWindows`. A control does not own a thread, and the public API does not expose native handles.

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/control.hpp>`](../include/view_ferry/control.hpp) | `view_ferry` | [`ViewFerry::control`](../CMakeLists.txt) |

## API index

| Category | API | Purpose |
| --- | --- | --- |
| Type | [`Control`](#control) | Base class for custom child windows |
| Geometry | [`set_position()`](#geometry) / [`position()`](#geometry) | Set or query the child position |
| Geometry | [`set_size()`](#geometry) / [`size()`](#geometry) | Set or query the child size |
| Visibility | [`show()`](#visibility-and-enabled-state) / [`hide()`](#visibility-and-enabled-state) / [`is_visible()`](#visibility-and-enabled-state) | Set or query the child's visibility |
| Enabled state | [`enable()`](#visibility-and-enabled-state) / [`disable()`](#visibility-and-enabled-state) / [`is_enabled()`](#visibility-and-enabled-state) | Set or query whether input callbacks are enabled |
| Attachment | [`is_attached()`](#visibility-and-enabled-state) | Query whether a native child is bound |
| Callbacks | [`on_create()`](#callbacks) / [`on_destroy()`](#callbacks) | Manage per-attachment resources |
| Drawing | [`DrawingContext`](../../drawing/docs/README.md) | Draw deterministic, platform-independent pixels |
| Drawing | [`invalidate()`](#callbacks) | Request a repaint through the owner queue |
| Callbacks | [`on_draw()`](#callbacks), mouse and key callbacks | Handle paint and raw input events |

## Usage notes

- Property operations are `noexcept` and return `ErrorCode` synchronously. They return `OUT_OF_MEMORY` if construction could not allocate internal state.
- The application owns the derived control. `MainWindows::attach()` and `MainWindows::detach()` borrow it and never transfer ownership.
- Controls are non-copyable and non-movable so their address remains stable while native resources or queued requests refer to them.
- Detached properties are stored by the control. Attached property operations, including queries, are synchronously queued to the owner UI thread.
- UI-thread calls still enter the queue. The thread pumps its message loop while waiting, so callbacks can reenter. Do not hold application locks across calls that may reenter.
- Queries update output arguments only on success. An unsuccessful call leaves the output unchanged. A successful update means the native operation completed, not that pixels have already appeared. The `DrawingContext` supplied to `on_draw()` uses the shared integer rasterizer; its documented pixel contract and cross-platform golden tests are in the [drawing module](../../drawing/docs/README.md).
- Stop all callers and callbacks before destroying the derived object. Do not destroy a control from its own callback. For stack objects, declare controls before windows so windows are destroyed first.

## API reference

### `Control`

```cpp
namespace view_ferry {
    class Control;
    struct ControlPosition;
    struct ControlSize;
    struct ControlDrawEvent;
    class DrawingContext;
    enum class MouseButton;
    struct MouseEvent;
    struct KeyEvent;
}  // namespace view_ferry
```

`Control` has a protected constructor and a public virtual destructor. Derived controls override callbacks using `noexcept`; the base class is non-copyable and non-movable.

### Geometry

`ControlPosition` stores signed pixel coordinates `{x, y}` relative to the parent's client area. The control starts at `{0, 0}`; negative coordinates are valid. `ControlSize` stores pixel dimensions `{width, height}`, defaulting to `{1, 1}`. Width and height must be positive. Invalid dimensions return `INVALID_ARGUMENT` and leave the stored size unchanged.

```cpp
ErrorCode set_position(const ControlPosition& position) noexcept;
ErrorCode position(ControlPosition& result) const noexcept;
ErrorCode set_size(const ControlSize& size) noexcept;
ErrorCode size(ControlSize& result) const noexcept;
```

### Visibility and enabled state

Visibility and enabled state belong to the control and default to `true`. Hiding or disabling the parent does not overwrite these child settings. A disabled control does not receive mouse or key callbacks.

```cpp
ErrorCode show() noexcept;
ErrorCode hide() noexcept;
ErrorCode is_visible(bool& visible) const noexcept;
ErrorCode enable() noexcept;
ErrorCode disable() noexcept;
ErrorCode is_enabled(bool& enabled) const noexcept;
ErrorCode is_attached(bool& attached) const noexcept;
```

The visibility query reports the control's own setting, not whether an ancestor currently makes it visible on screen. `is_attached()` reports whether a native child window is bound.

### Attachment and lifetime

Link [`ViewFerry::main_windows`](../../main_windows/docs/README.md) to use both the window and control APIs. Call `window.attach(control)` after the parent has been constructed. The owner UI thread creates the child and calls `on_create()` before attachment succeeds. If `on_create()` fails, the child is destroyed and its error is returned. Call `window.detach(control)` to destroy the child and release the association. Closing the parent also detaches its children.

Detach from window A before attaching to window B. Position, size, visibility and enabled state remain with the control. Each attachment has a new generation, so a request queued for an earlier attachment cannot modify a later one.

Duplicate attachment, detachment from the wrong parent, stale requests and synchronous calls from another window's UI thread return `INVALID_STATE`. Calls during shutdown can return `WINDOW_CLOSING`. Nested attach, detach and close requests made while a control callback is active are rejected to protect resources in use.

The derived object's lifetime must enclose every attachment. Finish detachment or close the parent, then wait for all callers and callbacks to finish before destroying the control. The base destructor cannot detach after derived members have started to expire.

### Callbacks

Callbacks run on the owning UI thread. Event references are valid only for the callback duration.

| Callback | Behavior |
| --- | --- |
| `ErrorCode on_create() noexcept` | Called after native creation and before first display. Defaults to `SUCCESS`. On failure, clean up partial initialization; the framework destroys the child and returns the error. |
| `void on_destroy() noexcept` | Called once for each successful creation, during native destruction. Release thread-affine resources here. Skipped when `on_create()` fails. |
| `void on_draw(const ControlDrawEvent&) noexcept` | Called during `WM_PAINT`; the event provides the dirty rectangle and a temporary, non-copyable `DrawingContext`. |
| `void on_draw_error(ErrorCode) noexcept` | Reports surface allocation or native presentation failures. |
| `invalidate()` | Synchronously queues a repaint request to the owner UI thread; drawing itself happens later. |
| `void on_mouse_down(const MouseEvent&) noexcept` | Receives a mouse-button press and the signed client-area position. |
| `void on_mouse_up(const MouseEvent&) noexcept` | Receives a mouse-button release and the signed client-area position. |
| `void on_mouse_move(const MouseEvent&) noexcept` | Receives pointer motion; `button` is `MouseButton::NONE`. |
| `void on_key_down(const KeyEvent&) noexcept` | Receives the Win32 virtual key code and whether this is a repeated press. |
| `void on_key_up(const KeyEvent&) noexcept` | Receives the released Win32 virtual key code; `repeat` is false. |

`MouseButton` is `NONE`, `LEFT`, `MIDDLE`, or `RIGHT`. A custom control interprets raw input and defines higher-level semantics. For example, a button decides whether a press/release sequence constitutes a click; `Control` does not synthesize click events.

## Example

```cpp
#include <view_ferry/main_windows.hpp>

struct Probe final : view_ferry::Control {
    void on_mouse_down(const view_ferry::MouseEvent& event) noexcept override {
        if (event.button == view_ferry::MouseButton::LEFT) {
            ++presses;
        }
    }
    unsigned presses = 0;
};

int main() {
    using view_ferry::ErrorCode;
    Probe probe;
    view_ferry::MainWindows window;
    if (probe.set_size({120, 40}) != ErrorCode::SUCCESS ||
        window.construct() != ErrorCode::SUCCESS ||
        window.attach(probe) != ErrorCode::SUCCESS) {
        return 1;
    }
    return window.detach(probe) == ErrorCode::SUCCESS ? 0 : 1;
}
```

This example exercises attachment and detachment with a hidden window. The [child-window integration test](../../main_windows/test/controls.cpp) covers input, callback reentry, shutdown and migration between windows.
