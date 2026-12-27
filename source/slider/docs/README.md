# Slider API

**English** · [简体中文](zh/README.md)

`view_ferry::Slider` is an integer control with a range, step and orientation.
Include [`<view_ferry/slider.hpp>`](../include/view_ferry/slider.hpp) and link
[`ViewFerry::slider`](../CMakeLists.txt).

## Properties

The default range is 0 through 100, the initial value is 0, the step is 1,
and the orientation is horizontal. `set_range(minimum, maximum)` requires
`minimum < maximum` and clamps the current value to the new range.
`set_value(value)` clamps the requested value. `set_step(step)` requires a
positive step. `set_orientation(orientation)` accepts `HORIZONTAL` and
`VERTICAL`. Invalid arguments return `INVALID_ARGUMENT`.

Setters and queries follow the [Control calling rules](../../control/docs/README.md).
They access detached state locally and use the owning UI thread after
attachment. A successful setter commits its logical state before returning.

## User edits

On Windows and Linux X11, a left-button press on the track maps the pointer
position to the range. The slider updates during the drag and uses the
release position to finish it. Dragging past either end clamps to the nearest
endpoint. Loss of capture or focus, hiding and disabling cancel a drag.
A focused slider uses the configured step for each arrow-key press. Home jumps
to the minimum and End to the maximum. Windows ignores repeated key-down
events.

Derived controls can override this protected hook.

```cpp
virtual void on_value_edited(int value) noexcept;
```

The owning UI thread calls it once for each input operation that commits a
different value. The value and its observation record are already updated.
The base hook does nothing. Public setters, range changes, model binding
updates, initialization and input that resolves to the same value do not
call the hook.

The release operation settles its drag and releases capture before calling the
hook for the final position. Synchronous calls made from the hook can dispatch
more messages, so later edits can run before the hook returns. Keep the
object alive and follow the [Control lifetime rules](../../control/docs/README.md#attachment-and-lifetime).

## Observation

Attachment publishes `minimum`, `maximum`, `value`, `step` and
`orientation`. Later writes publish only fields that change. Each successful
value change retains its own observation revision. A range update widens its
bounds as needed, records a clamped value if necessary, and then narrows the
bounds. This keeps the published value in range at every revision. A publish
failure can leave an already committed part of the range change in place.
Retrying the setter applies any remaining changes.

The [Win32 interaction test](../test/interaction.cpp) covers repeated
movement, capture release, keyboard input and reentrant model writeback.
The [X11 interaction test](../test/x11_interaction.cpp) covers horizontal and
vertical drags, overshoot, keyboard input, cancellation and native pixels.
