# ScrollView contract

**English** · [简体中文](zh/contract.md)

## Content lifetime

A view borrows one `Control` at a time. Repeating a registration for the same
control succeeds. Registering the view itself returns `INVALID_ARGUMENT`.
Attempting to register a different control while content is registered
returns `INVALID_STATE`. Call `clear_content()` before replacing it. Follow the
[window's detachment order](../../main_windows/docs/README.md#detach) and
detach any descendants of the content before clearing it. Detaching the view
releases the content registration. Registration before attachment defers
application of the content geometry until attachment.

## Geometry and errors

`set_content_size(const ControlSize&)` selects manual sizing. Negative
dimensions return `INVALID_ARGUMENT` and leave the extent unchanged.
`set_auto_size(bool)` enables or disables measurement. Automatic sizing
runs on attachment and reflow, as well as when adding content or enabling
automatic sizing while attached. Failed measurement returns the control's
error when the operation returns a result. Disabling measurement retains the
last calculated extent. Queries leave their output arguments unchanged on
failure.

The content origin is the negative of the effective scroll offset.
Each axis clamps the offset to the interval from zero to the extent minus the
viewport size, or to zero when the content fits. The view also clamps the
stored offset after its viewport or content size changes.

## Input and observation

The built-in vertical scrollbar starts disabled. When enabled, the view
reserves up to 12 client units on its right edge and keeps the content
viewport at least one unit wide. The reserved strip remains stable when
content starts or stops overflowing. `viewport_size()` and automatic content
measurement use the width excluding the strip. Horizontal offsets remain
available through the existing API.

On Windows and Linux X11, the themed track and thumb appear when content overflows
vertically and the strip has space for it. Drag the thumb to scroll or click
the track to move one viewport height. Hiding or disabling the view,
losing mouse capture, or removing the need for the thumb ends a drag.
The scrollbar is part of built-in ScrollView drawing. Enabling it on a
derived ScrollView returns `INVALID_STATE`, so custom painting keeps its
own drawing path for the entire attachment.

Small wheel deltas accumulate into a full notch. ScrollView follows the
Windows wheel setting for lines or pages. On Linux X11, it scrolls three lines
per notch. A vertical wheel event can reach
another ScrollView when the inner view cannot scroll further in that direction.
Focusing a descendant reveals its visible region in nested viewports. Scrolling
does not transfer focus.

The observation host exposes the logical properties `content_width`,
`content_height`, `offset_x`, `offset_y`, and `has_content`.

## Threading

All public calls are synchronous and may originate on any application
thread. Attached operations run on the owning UI thread. Detached operations
store the registration and size under the view's lock. The control attachment
checks cancel requests when its window closes or the view detaches. Reentrant
writes during a content or layout update return `INVALID_STATE`. A scroll
request queued for an active ScrollView uses the content it has when the
request is executed.
