# ScrollView

**English** · [简体中文](zh/README.md)

`view_ferry::ScrollView` shows one borrowed control through a clipped
viewport. Link `ViewFerry::scroll_view` and include
[`<view_ferry/scroll_view.hpp>`](../include/view_ferry/scroll_view.hpp).

## API index

| API | Behavior |
| --- | --- |
| `set_content`, `clear_content`, `has_content` | Register, detach, or query the single content control. |
| `set_content_size` | Set an explicit nonnegative extent and switch to manual sizing. |
| `set_auto_size` | Enable content measurement at the viewport width, or keep the last extent as a manual size. |
| `set_vertical_scrollbar` | Enable the built-in vertical scrollbar and reserve its strip. |
| `content_size`, `viewport_size` | Read the current scrollable extent or the viewport size. |
| `set_scroll_offset`, `scroll_offset` | Set or read the clamped offset on both axes. |

## Usage

The application owns the content object and keeps it alive until
`clear_content()` completes or the view detaches. The default sizing mode is
manual. In automatic mode, the attached view measures its content at the
current viewport width. The content fills the viewport and grows when its
measurement is larger. Use a responsive container as content to reflow a
long form when the window narrows.

On Windows a vertical wheel message first goes to the control under its
screen coordinates within the receiving window. This also works when a
sibling has focus. If no child is hit, delivery starts at the original
recipient. Unconsumed input travels up the parent chain once. A ScrollView
passes scrolling onward when it reaches its limit. Keyboard
focus entering a descendant adjusts the offset to show it. Ordinary scrolling
leaves focus on its current control.

On Linux X11, the wheel starts at the control under the pointer and passes
up its ancestors until a control consumes it. A wheel step moves three
lines. Moving keyboard focus into a descendant reveals it in the viewport.

Enable the optional scrollbar on Windows or Linux X11 with
`set_vertical_scrollbar(true)`.
Drag its thumb for continuous scrolling or click the track to move by one
viewport height. The track and thumb use the current window theme.

See [geometry, lifetime, and threading](contract.md) for details.

## Example

```cpp
#include <view_ferry/panel.hpp>
#include <view_ferry/scroll_view.hpp>

view_ferry::ErrorCode configure_view(view_ferry::ScrollView& view,
                                     view_ferry::Panel& content) noexcept {
    const auto status = view.set_auto_size(true);
    if (status != view_ferry::ErrorCode::SUCCESS) {
        return status;
    }
    return view.set_content(content);
}
```

Populate the panel and give the view its viewport size through the outer
layout. Attach the view to enable measurement, clipping, and scrolling.
