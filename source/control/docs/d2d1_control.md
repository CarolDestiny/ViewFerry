# D2D1Control API

**English** · [简体中文](zh/d2d1_control.md)

Derive from `view_ferry::D2D1Control` to draw a custom Windows control directly
onto its Direct2D target. It inherits the attachment, input, focus and invalidation
APIs of [Control](README.md).

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/d2d1_control.hpp>`](../include/view_ferry/d2d1_control.hpp) | `view_ferry` | [`ViewFerry::control`](../CMakeLists.txt) |

| API | Purpose |
| --- | --- |
| [`D2D1Control`](#d2d1control) | Base class for Windows native custom controls |
| [`on_draw_d2d1()`](#on_draw_d2d1) | Paint custom content on the owner UI thread |
| [`D2D1DrawEvent`](#d2d1drawevent) | Read the client size, resource generation and borrowed target |

## Calling rules

- The type is available when compiling for Windows. Include the Windows SDK
  header `<d2d1.h>` to use the target methods.
- The application owns the derived object and must finish detaching it before
  its members are destroyed. Use `on_destroy()` on the owner UI thread to
  release any retained Direct2D resources.
- The event and its target are borrowed only for the duration of the paint
  callback. Keep all drawing on that UI thread. Leave `BeginDraw`, `EndDraw`
  and presentation to ViewFerry. Balance every clip or layer pushed by the
  callback and preserve the framework's outer clip.
- ViewFerry clears the damaged area to the control's theme background before
  calling the painter. With validation enabled by `set_error(true)`, it draws
  the themed outline after successful custom content.

The first Direct2D paint lazily creates a single-threaded factory for the
top-level window's UI thread. Descendant controls use that factory and
keep separate HWND render targets and cached drawing resources. Resize,
DPI changes and target recovery preserve the factory for subsequent
draws. Native window closure releases the factory on its UI thread after
the descendants release their targets. Reattaching a control in another
window uses that window's factory and a new target generation.

## API reference

### D2D1Control

The class has a protected constructor and a public virtual destructor. It
opts into the Direct2D renderer when constructed. Portable custom controls still
use [`Control::on_draw()`](README.md#callbacks), and built-in controls continue
to use their platform painters.

### on_draw_d2d1

```cpp
virtual ErrorCode on_draw_d2d1(const D2D1DrawEvent& event) noexcept = 0;
```

Draw the control in client coordinates. ViewFerry clips drawing to the damage
rectangle and repaints the full client after a target recreation or resize.
A single drawing unit at callback entry corresponds to one client pixel.
Each callback starts with the framework's transform, antialiasing, text
parameters, tags and DPI. The framework restores those properties after the
callback.

Return `SUCCESS` after issuing draw commands. A failure returned by the callback
is forwarded to `on_draw_error()`. A Direct2D state, resource or presentation
failure found by the framework is reported as `WINDOW_OPERATION_FAILED`.
If Direct2D requests target recreation, ViewFerry schedules a fresh frame.
Calling `invalidate()` from a callback schedules drawing after the current paint
completes. As with Control, queued requests can pump other messages while
the callback runs.

### D2D1DrawEvent

| Field | Meaning |
| --- | --- |
| `ControlSize size` | Full client dimensions in pixels |
| `Theme theme` | Theme snapshot for the current frame. A reentrant theme update takes effect on a later frame. |
| `std::uint64_t target_generation` | Use to detect when to discard cached target-dependent resources. Resize, recreation and reattachment can change it. |
| `ID2D1RenderTarget& target` | Borrowed Direct2D render target |

## Example

```cpp
#include <view_ferry/d2d1_control.hpp>

#include <d2d1.h>
#include <wrl/client.h>

class Canvas final : public view_ferry::D2D1Control {
protected:
    view_ferry::ErrorCode on_draw_d2d1(
        const view_ferry::D2D1DrawEvent& event) noexcept override {
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        if (FAILED(event.target.CreateSolidColorBrush(
                D2D1::ColorF(event.theme.accent), brush.GetAddressOf()))) {
            return view_ferry::ErrorCode::WINDOW_OPERATION_FAILED;
        }
        event.target.FillRectangle(
            D2D1::RectF(4, 4, static_cast<float>(event.size.width - 4),
                        static_cast<float>(event.size.height - 4)),
            brush.Get());
        return view_ferry::ErrorCode::SUCCESS;
    }
};
```

Set the canvas to a size greater than 8 × 8 and attach it to a
[MainWindows](../../main_windows/docs/README.md). The
[Direct2D control test](../test/d2d1_control.cpp) covers draw dispatch,
resource generation, paint errors and deferred DPI resets.
