# ScrollView contract notes

## Content lifetime

The view stores a borrowed `Control&`. A content control can belong to one
parent at a time. `set_content()` rejects a second content while one is still
registered. `clear_content()` completes on the owning window thread and only
then releases the borrowed registration. The view destructor requires the
content to have been cleared or detached by the owning window lifecycle.

## Geometry

`viewport_size()` reports the current client size of the view. A content size
must have non-negative dimensions. The effective range for each axis is

```text
maximum_offset = max(content_extent - viewport_extent, 0)
```

`set_scroll_offset()` stores the clamped result and moves the content to
`(-offset_x, -offset_y)`. Repeating a request with the same clamped value does
not publish a duplicate state change.

## Threading and stale requests

All public calls may originate on any application thread. Attached operations
use the existing synchronous owner-thread queue. A content registration has a
generation. `clear_content()`, replacement after a clear, and window shutdown
advance the generation, so queued geometry work from the old registration
returns `INVALID_STATE` and cannot update a replacement content control.

## Focus and observation

The view does not take focus for ordinary scrolling. The focused descendant
remains focused while its window stays attached. A detached or destroyed child
cannot receive later focus or geometry requests. State publication uses the
logical properties `content_width`, `content_height`, `offset_x`, `offset_y`,
and `has_content`.

## Required tests

- detached content size and offset clamping
- viewport smaller and larger than content
- replacing content only after clear
- content position equals the negated clamped offset
- stale geometry request rejected after clear
- parent close clears the content registration
- focused descendant remains focused after scrolling
- public header compiles under C++11 and C++17
