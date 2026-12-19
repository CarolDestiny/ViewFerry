# TextEdit API

**English** · [简体中文](zh/README.md)

`view_ferry::TextEdit` is the first logical text value control. It owns a UTF-8 value and follows the queue, ownership, and attachment rules of [`Control`](../../control/docs/README.md).

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/text_edit.hpp>`](../include/view_ferry/text_edit.hpp) | `view_ferry` | [`ViewFerry::text_edit`](../CMakeLists.txt) |

## Current scope

This milestone implements value storage and synchronous cross-thread reads and writes. It does not yet draw glyphs or implement caret movement, selection, scrolling, input-method composition, undo, or native clipboard behavior.

## API

```cpp
namespace view_ferry {
    class TextEdit : public Control {
    public:
        TextEdit() noexcept;
        ~TextEdit() noexcept override;

        ErrorCode set_text(const std::string& text) noexcept;
        ErrorCode text(std::string& result) const noexcept;
    };
}  // namespace view_ferry
```

`set_text()` copies a valid UTF-8 value. Empty text is valid. The value can be set before attachment and survives attachment, detachment, and recreation. Invalid UTF-8 returns `INVALID_ARGUMENT` and preserves the previous value. Allocation failures return `OUT_OF_MEMORY`.

After attachment, reads and writes run synchronously on the owning window thread. `text()` leaves its output unchanged when it fails. Remote state replay must update the value without invoking an application callback solely because the value changed.

## Verification

- [`test/text.cpp`](../test/text.cpp) covers UTF-8 values, empty text, invalid sequences, and failed-update preservation.
- On Windows, [`test/lifecycle.cpp`](../test/lifecycle.cpp) covers a value set before attachment, a worker-thread update while attached, and value preservation after detachment.

The control remains a logical value layer. Rendering and user editing will be added through separate contracts.
