# Control API

**English** · [简体中文](zh/README.md)

`view_ferry::Control` is the base class for custom child-window controls. Each attached control uses the UI thread of its parent `MainWindows`. On Windows, the backend manages its child window and window procedure.

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/control.hpp>`](../include/view_ferry/control.hpp) | `view_ferry` | [`ViewFerry::control`](../CMakeLists.txt) |

## API index

| Category | API | Purpose |
| --- | --- | --- |
| Type | [`Control`](#control) | Base class for custom child windows |
| Geometry | [`set_position()`](#geometry) / [`position()`](#geometry) | Set or query the child position |
| Geometry | [`set_size()`](#geometry) / [`size()`](#geometry) | Set or query the child size |
| Layout | [`measure()`](#measurement-and-theme) | Read the preferred size at an available width |
| Appearance | [`theme()`, `set_error()`, `has_error()`](#measurement-and-theme) | Read inherited resources and manage validation state |
| Visibility | [`show()`](#visibility-and-enabled-state) / [`hide()`](#visibility-and-enabled-state) / [`is_visible()`](#visibility-and-enabled-state) | Set or query the child's visibility |
| Enabled state | [`enable()`](#visibility-and-enabled-state) / [`disable()`](#visibility-and-enabled-state) / [`is_enabled()`](#visibility-and-enabled-state) | Set or query whether input callbacks are enabled |
| Attachment | [`is_attached()`](#visibility-and-enabled-state) | Query whether a native child is bound |
| Control tree | [`parent()`](#control-tree) / [`child_count()`](#control-tree) | Find the parent control or count its immediate children |
| Observation | [`observation_type()`](#observation-type) | Report the logical control type |
| Observation | [`SharedControl`](shared_control.md) | Publish selected data from a custom-drawn control |
| Callbacks | [`on_create()`](#callbacks) / [`on_destroy()`](#callbacks) | Manage per-attachment resources |
| Drawing | [`DrawingContext`](../../drawing/docs/README.md) | Customize appearance through the portable drawing API |
| Drawing | [`D2D1Control`](d2d1_control.md) | Draw directly with Direct2D in a Windows custom control |
| Drawing | [`CairoControl`](cairo_control.md) | Draw directly with Cairo in an X11 custom control |
| Drawing | [`invalidate()`](#callbacks) | Request a repaint through the owner queue |
| Focus | [`focus()`](#keyboard-focus) / [`focus_if_unset()`](#keyboard-focus) / [`is_focused()`](#keyboard-focus) | Request or query keyboard focus |
| Callbacks | [`on_draw()`](#callbacks), mouse, key, text and composition callbacks | Handle paint and raw input events |

## Usage notes

- Property operations are `noexcept` and return `ErrorCode` synchronously. They return `OUT_OF_MEMORY` if construction could not allocate internal state.
- The application owns the derived control. `MainWindows::attach()` and `MainWindows::detach()` borrow it and never transfer ownership.
- Controls are non-copyable and non-movable so their address remains stable while native resources or queued requests refer to them.
- Detached properties are stored by the control. Attached property operations, including queries, are synchronously queued to the owner UI thread.
- Ordinary UI-thread calls pump the queue and may reenter callbacks. Avoid holding application locks across these calls. During measurement and arrangement, same-window control requests run directly on the owner thread to keep one pass together. Tree changes during that pass return `INVALID_STATE`.
- Queries only update output arguments on success. A successful update means the native operation completed, not that pixels have appeared. Draw through `event.context` in `on_draw()`. Backends follow the [drawing module](../../drawing/docs/README.md) visual contract, not a byte identity guarantee.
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
    struct ContextMenuEvent;
    struct KeyEvent;
    struct TextInputEvent;
    enum class TextCompositionPhase;
    struct TextCompositionEvent;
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

### Measurement and theme

`measure(int available_width, ControlSize& result) const noexcept` returns the
preferred size at a positive client width. The base implementation uses the
current size with width capped to the available space. Text controls use
DirectWrite metrics. A label can grow vertically as its text wraps.
[Panel](../../panel/docs/README.md) measures its children recursively.

Override `on_measure(int, ControlSize&) const noexcept` for custom sizing.
Return positive dimensions on success. A detached measurement holds the
control's mutex. Read local data and `theme()` directly, and measure only
children. Calling other public methods on the same detached control can
deadlock. Override `on_layout()` for a container's UI-thread arrangement.
Call `MainWindows::relayout()` after changing custom content. The wheel hook
returns true to consume an event. Ancestors receive `on_descendant_focus`
from the nearest parent outward.

`theme(Theme&)` copies the window's [theme](theme.md). Detached controls use
the light defaults. `set_error(bool)` and `has_error(bool&)` manage an
independent validation flag. On Windows, built-in painters and `D2D1Control`
include the themed outline after their content. A portable custom painter
chooses how to indicate errors.

### Visibility and enabled state

Visibility and enabled state belong to the control and default to `true`. Hiding or disabling a parent preserves the child's settings and suppresses its pointer, keyboard, and committed text input.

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

### Observation type

`const char* observation_type() const noexcept` returns the stable logical type used by the in-process observation model. The base implementation returns `"control"`. A derived control can override the protected `on_observation_type()` hook with a static string literal. The returned pointer is borrowed and must remain valid for the lifetime of the control.

The framework invokes its protected attachment hook after a child has been bound to an observation identity. Built-in controls use this point to publish their initial logical properties. Application controls should keep observation publication separate from application callbacks.

### Attachment and lifetime

Link [`ViewFerry::main_windows`](../../main_windows/docs/README.md) to use both the window and control APIs. Call `window.attach(control)` after the parent has been constructed. The owner UI thread creates the child and calls `on_create()` before attachment succeeds. If `on_create()` fails, the child is destroyed and its error is returned. Call `window.detach(control)` to destroy the child and release the association. Closing the parent also detaches its children.

Detach from window A before attaching to window B. Position, size, visibility and enabled state remain with the control. Each attachment has a new generation, so a request queued for an earlier attachment cannot modify a later one.

Duplicate attachment, detachment from the wrong parent, stale requests and synchronous calls from another window's UI thread return `INVALID_STATE`. Calls during shutdown can return `WINDOW_CLOSING`. Nested attach, detach and close requests made while a control callback is active are rejected to protect resources in use.

The derived object's lifetime must enclose every attachment. Finish detachment or close the parent, then wait for all callers and callbacks to finish before destroying the control. The base destructor cannot detach after derived members have started to expire.

### Control tree

```cpp
ErrorCode parent(Control*& result) const noexcept;
ErrorCode child_count(std::size_t& result) const noexcept;
```

`parent()` returns a borrowed pointer to the immediate parent control. It
writes `nullptr` for a detached control or a direct child of `MainWindows`.
Keep the parent alive while using the pointer. A later detach may change the
relationship.

`child_count()` counts immediate children. A detached control reports zero.
Both queries follow the normal dispatch rules and preserve their output on
failure.

### Keyboard focus

`ErrorCode focus() noexcept` requests keyboard focus. The control must be attached, visible and enabled, otherwise it returns `INVALID_STATE`. A failed native focus change returns `WINDOW_OPERATION_FAILED`. `ErrorCode is_focused(bool& focused) const noexcept` queries actual focus and reports `false` when detached. Both follow the queue and shutdown rules above.

Use `ErrorCode focus_if_unset() noexcept` to set initial focus after `show()`.
The window thread checks for a focused child when it processes the request.
It keeps that child and returns `SUCCESS` if one exists, or requests focus
for the target under the same eligibility and error rules as `focus()`.
An early press on a different button therefore survives the queued default.
Check `is_focused()` for the result. Use `focus()` to move to an invalid field.

Tab moves focus forward in each window's attachment order. Shift+Tab moves backward. Traversal wraps and skips controls hidden or disabled by themselves or an ancestor. Derived controls can override `on_tab_stop() const noexcept` to return `false`. The backend reads this setting on attachment and still supports programmatic `focus()` for eligible controls that opt out of traversal.

On Windows, hiding or disabling a control releases keyboard focus held by
that control or its descendants. If focus stays in the affected subtree
after the native operation, the backend moves it to the visible, enabled
top-level window. The next Tab or Shift+Tab then starts at the first or last
eligible control. If an ancestor redirects focus from its
`on_descendant_focus` callback, the final focused control receives
`on_focus_gained`.

### Callbacks

Callbacks run on the owning UI thread. Event references are valid only for the callback duration.

For a portable custom control, derive from `Control` and implement `on_draw()`.
On Windows this path draws to a CPU surface and uploads the bitmap for presentation.
Use [`D2D1Control`](d2d1_control.md) for direct Windows rendering or
[`CairoControl`](cairo_control.md) for the X11 frame.
Built-ins such as `Button` always use their platform painters, including in
subclasses that override `on_draw()`.

| Callback | Behavior |
| --- | --- |
| `ErrorCode on_create() noexcept` | Called after native creation and before first display. Defaults to `SUCCESS`. On failure, clean up partial initialization; the framework destroys the child and returns the error. |
| `void on_destroy() noexcept` | Called once for each successful creation, during native destruction. Release thread-affine resources here. Skipped when `on_create()` fails. |
| `void on_draw(const ControlDrawEvent&) noexcept` | Called during `WM_PAINT`; the event provides the dirty rectangle and a temporary, non-copyable `DrawingContext`. |
| `void on_draw_error(ErrorCode) noexcept` | Reports surface allocation or native presentation failures. |
| `invalidate()` | Synchronously queues a repaint request to the owner UI thread; drawing itself happens later. |
| `void on_mouse_down(const MouseEvent&) noexcept` | Receives a mouse-button press and the signed client-area position. |
| `void on_mouse_up(const MouseEvent&) noexcept` | Receives a mouse-button release and the signed client-area position. |
| `bool on_context_menu(const ContextMenuEvent&) noexcept` | On Windows, return `true` after handling a menu request. The default returns `false`. |
| `bool on_mouse_wheel(int delta) noexcept` | On Windows, return `true` to consume the vertical wheel input or `false` to let an ancestor handle it. |
| `void on_mouse_move(const MouseEvent&) noexcept` | Receives pointer motion; `button` is `MouseButton::NONE`. |
| `void on_mouse_enter() noexcept` / `void on_mouse_leave() noexcept` | Track pointer entry and exit in the client area. |
| `void on_mouse_capture_lost() noexcept` | Capture ended, including explicit release. |
| `void on_focus_gained() noexcept` / `void on_focus_lost() noexcept` | The child gained or lost keyboard focus. |
| `void on_cancel_interaction() noexcept` | Clear transient input on system cancellation, focus loss, hide, disable or destruction. Notifications may repeat. |
| `void on_key_down(const KeyEvent&) noexcept` | Receives the Win32 virtual key code, repeat state, Shift state, and Control state. |
| `void on_key_up(const KeyEvent&) noexcept` | Receives the released Win32 virtual key code, Shift state, and Control state; `repeat` is false. |
| `void on_text_input(const TextInputEvent&) noexcept` | Receives a decoded Unicode scalar from `WM_CHAR`. Surrogate pairs arrive as one code point. |
| `void on_text_composition(const TextCompositionEvent&) noexcept` | Receives an IME preview, committed text, or cancellation notification. |

`MouseButton` is `NONE`, `LEFT`, `MIDDLE`, or `RIGHT`. A custom control interprets raw input and defines higher-level semantics. For example, a button decides whether a press/release sequence constitutes a click; `Control` does not synthesize click events.

Windows and X11 send a context request after a right-button release inside the
control. The raw `on_mouse_up` still runs first. Open a menu in only one
of these handlers. For a pointer request, `position` uses client pixels.
For the Menu key, Shift+F10 or a native keyboard request, `keyboard` is
`true` and `position` is `{0, 0}`. Choose a point near the selection.
Returning `true` consumes the shortcut before `on_key_down`. See
[ContextMenu](../../menu/docs/context_menu.md). Rebuild the library and
all derived controls together when updating this virtual interface.

`TextInputEvent::code_point` is a Unicode scalar value. Control callbacks receive printable and control input through separate raw key and text events. The base callback ignores text input, so controls opt in by overriding it. The Windows backend drops an unmatched low surrogate and reports an unmatched high surrogate as U+FFFD.

`TextCompositionEvent::text` is a temporary UTF-8 string valid only during the callback. `TextCompositionPhase::UPDATE` replaces the current preview, `COMMIT` reports text that must become part of the committed value, and `CANCEL` discards the preview. When a Windows composition message contains both result and composition strings, the backend copies both strings, releases the input context, and sends `COMMIT` before `UPDATE`. A nested composition, loss of focus or editor reset during the commit discards the stale preview. The base callback ignores composition events. A control should keep preview text separate from its committed value until a `COMMIT` event arrives.

`KeyEvent::shift` reports whether Shift was held when the key message was dispatched. The Windows backend reads the state on the owning UI thread.

`KeyEvent::control` reports whether Control was held when the key message was dispatched. The Windows backend reads the state on the owning UI thread.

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
