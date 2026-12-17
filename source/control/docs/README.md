# Control API

**English** · [简体中文](zh/README.md)

[`view_ferry::Control`](../include/view_ferry/control.hpp) is the base class for custom child windows. Link `ViewFerry::control` to define a derived control. Linking `ViewFerry::main_windows` also provides the control library for use with [MainWindows](../../main_windows/docs/README.md). Each Win32 attachment creates a `ViewFerry.Control` child with its own `HWND`. Its window procedure handles input and paint messages on the parent's UI thread. Native handles stay private.

## Properties

All operations are synchronous, return `ErrorCode`, and are `noexcept`. Queries write their result by reference only on success. Operations return `OUT_OF_MEMORY` if construction could not allocate internal state.

| API | Meaning and default |
| --- | --- |
| `set_position(const ControlPosition&)`, `position(ControlPosition&) const` | Pixel coordinates `{x, y}` in the parent's client area. Defaults to `{0, 0}`. Negative coordinates are valid |
| `set_size(const ControlSize&)`, `size(ControlSize&) const` | Pixel dimensions `{width, height}`. Defaults to `{1, 1}`. Nonpositive dimensions return `INVALID_ARGUMENT` and leave the size unchanged |
| `show()`, `hide()`, `is_visible(bool&) const` | The child's own visibility setting, initially true. Hiding the parent preserves it |
| `enable()`, `disable()`, `is_enabled(bool&) const` | The child's own enabled setting, initially true. Disabled controls skip mouse and key callbacks |
| `is_attached(bool&) const` | Whether a native child is bound. Initially false |

Detached controls read and write their own configuration under a lock. Attached operations, including queries, enter the owner's message queue and wait for a result. The UI thread continues dispatching while waiting, so callbacks can reenter. Avoid holding locks across reentrant calls. A successful operation does not guarantee that pixels have appeared yet.

## Attachment and lifetime

The application owns the derived object. Controls cannot be copied or moved and support deletion through a base pointer. `window.attach(control)` creates the native child. `window.detach(control)` destroys it. Closing the parent also detaches its children. Detach from A before attaching to B. Geometry, visibility and enabled settings survive migration. Each attachment has a distinct generation so stale requests cannot modify a new attachment.

**Before derived destruction starts, complete detachment or close the parent and wait for all callers and callbacks accessing the object to finish.** Do not destroy a control from a callback. The base destructor runs after derived members are gone. For stack storage, declaring the control before the window lets the window clean up first.

Duplicate attachment, detachment from the wrong parent, stale requests and synchronous submissions between UI threads return `INVALID_STATE`. Shutdown can return `WINDOW_CLOSING`. While a control callback is active, nested attachment, detachment and close requests on that window are rejected to protect resources in use.

## Protected virtual functions

Callbacks run on the owner UI thread. Use `noexcept override` and borrow event references only for the duration of the call.

| Callback | Timing and arguments |
| --- | --- |
| `ErrorCode on_create()` | After native creation, before first display. Defaults to `SUCCESS`. On failure clean up partial initialization. The framework destroys the child and returns the error to the caller |
| `void on_destroy()` | Release thread-affine resources once per successful creation during child destruction. Skipped after a failed creation |
| `void on_draw(const ControlDrawEvent&)` | Receives the dirty rectangle's `origin` and `size` during `WM_PAINT`. No Direct2D drawing context is available yet |
| `void on_mouse_down(const MouseEvent&)`, `on_mouse_up`, `on_mouse_move` | `position` is relative to the child's client area and signed. `button` is `LEFT`, `MIDDLE`, `RIGHT`, or `NONE` for motion |
| `void on_key_down(const KeyEvent&)`, `on_key_up` | `key` holds the Win32 virtual key code. `repeat` marks repeated presses and is false on release |

Derived controls interpret input. For example, a button can use the press and release positions to decide whether to emit a click. The base class does not synthesize clicks.

## Example

```cpp
#include <view_ferry/main_windows.hpp>

struct Probe final : view_ferry::Control {
    void on_mouse_down(const view_ferry::MouseEvent& event) noexcept override {
        if (event.button == view_ferry::MouseButton::LEFT) ++presses;
    }
    unsigned presses = 0;
};

int main() {
    using view_ferry::ErrorCode;
    Probe probe;
    view_ferry::MainWindows window;
    if (probe.set_size({120, 40}) != ErrorCode::SUCCESS ||
        window.construct() != ErrorCode::SUCCESS ||
        window.attach(probe) != ErrorCode::SUCCESS) return 1;
    return window.detach(probe) == ErrorCode::SUCCESS ? 0 : 1;
}
```

This example exercises attachment and detachment with a hidden window. The [child window integration test](../../main_windows/test/controls.cpp) covers input, callback reentry and migration between windows.
