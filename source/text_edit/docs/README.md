# TextEdit API

**English** · [简体中文](zh/README.md)

`view_ferry::TextEdit` is the first logical text value control. It owns a committed UTF-8 value and follows the queue, ownership, and attachment rules of [`Control`](../../control/docs/README.md).

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/text_edit.hpp>`](../include/view_ferry/text_edit.hpp) | `view_ferry` | [`ViewFerry::text_edit`](../CMakeLists.txt) |

## Current scope

Windows Direct2D and Linux X11 support single-line Unicode presentation,
keyboard and mouse editing, selection, horizontal scrolling, undo and redo.
Value storage, synchronous cross-thread access, and native clipboard commands
are available on both backends. Windows also supports basic input-method
composition.

## API

```cpp
namespace view_ferry {
    class TextEdit : public Control {
    public:
        TextEdit() noexcept;
        ~TextEdit() noexcept override;

        ErrorCode set_text(const std::string& text) noexcept;
        ErrorCode set_text_if_changed(const std::string& text) noexcept;
        ErrorCode reset_text(const std::string& text) noexcept;
        ErrorCode text(std::string& result) const noexcept;
        ErrorCode set_selection(std::size_t start, std::size_t end) noexcept;
        ErrorCode select_all() noexcept;
        ErrorCode selection(std::size_t& start, std::size_t& end) const noexcept;
        ErrorCode copy_selection() noexcept;
        ErrorCode cut_selection() noexcept;
        ErrorCode paste() noexcept;
        ErrorCode undo() noexcept;
        ErrorCode redo() noexcept;

    protected:
        virtual void on_text_edited(const std::string& text) noexcept;
        virtual void on_submit() noexcept;
        virtual void on_cancel() noexcept;
    };
}  // namespace view_ferry
```

`set_text()` copies a valid UTF-8 value. Empty text is valid. The value can be set before attachment and survives attachment, detachment, and recreation. Invalid UTF-8 returns `INVALID_ARGUMENT` and preserves the previous value. Allocation failures return `OUT_OF_MEMORY`.

`set_text_if_changed()` applies the same replacement when the requested
UTF-8 bytes differ from the committed value. It compares and updates in one
owner-thread request or under the detached control lock. Equal text returns
`SUCCESS` and preserves the caret, selection, composition preview and undo
and redo history. This path leaves repaint and observation state unchanged.
It is suitable for writing a model value back to an editor after a local edit.

Use `reset_text()` when the field starts editing another record. A successful
reset clears both history stacks and the composition preview, and moves the
caret to the end, including when the requested text matches the current value.
On Windows a reset of the focused field also asks the IME to cancel active
composition text. If the IME refuses, the reset returns
`WINDOW_OPERATION_FAILED`. Invalid UTF-8 leaves the text and history unchanged.
A reset publishes the text property only when the committed value changes.

After attachment, reads and writes run synchronously on the owning window thread. `text()` leaves its output unchanged when it fails. Remote state replay must update the value without invoking an application callback solely because the value changed.

When the parent exposes its observation stream, the edit publishes its committed UTF-8 value as the logical `text` property. The initial value is published during attachment. Public writes, keyboard edits, clipboard edits, input-method commits, and undo or redo publish a new revision when the text changes. Composition previews affect presentation only.

Override `on_text_edited()` to handle successful local edits such as typing, deletion, keyboard undo or redo, and input-method commits. The callback runs once on the owning UI thread after the value, selection, and observation change have been committed and the input-method context has been released. Its argument is a stable snapshot borrowed for the callback. The callback can read `text()` and `selection()` or write through either setter.
A reentrant write leaves the borrowed snapshot intact. A call to `set_text()`,
a different value passed to `set_text_if_changed()`, or a selection write
discards any preview carried by the same native input message.

Attachment, remote replay, and public calls to the text setters, `reset_text()`,
`undo()`, `redo()`, and the clipboard methods leave this callback quiet. Selection changes, caret movement, composition preview, cancellation, and replacing a selection with the same text also leave it quiet.

A focused field calls `on_submit()` for Enter and `on_cancel()`
for Escape. These optional protected hooks run on the owning UI thread.
Modified keys, auto-repeat and keys used during an input-method composition
leave the hooks quiet. Changing focus ends the preview without submitting or
cancelling the application edit. The application can use the hooks to decide
whether to save or discard its draft.

An attached `TextEdit` uses DirectWrite on Windows and Cairo with Pango on
X11. Both draw a vertically centered line with a focus-sensitive border. Values that exceed the visible width scroll horizontally to keep the active caret visible while the text area remains clipped to the control. A solid caret is drawn at the active insertion point while the control is focused. Blinking is not implemented yet.

`set_text()` always places the insertion point at the end of the value, even when the text is unchanged. Left and right arrows move it by Unicode code point, Shift with either arrow extends the selection by code point, printable Unicode input inserts one scalar value, and an initial non-repeating Backspace removes one UTF-8 code point. Delete removes the next code point or the selected range. Selection ranges use Unicode code-point indices with an inclusive start and exclusive end. Input replaces a selected range, and Backspace deletes it. Invalid ranges return `INVALID_ARGUMENT` and leave the selection unchanged. A focused control paints the selected range with a highlight.

`select_all()` selects the complete committed value in one request. It puts the
anchor at the beginning and the active end at the end of the text. Empty text
has an empty selection. Like an explicit range selection, this call discards
the local composition preview and keeps the value and its undo and redo
history. It can also be used before attachment.

Ctrl+A selects all text in the focused field. Home and End move
the caret to the start or end of the value. Control with Home or End uses
the same boundaries in this single-line field. Shift with either key
extends or shrinks the selection from its existing anchor, including when
the direction reverses. A pending composition keeps control of these
keyboard shortcuts. Navigation does not publish a text revision or call
the text edit, submit or cancel hooks.

Mouse dragging uses native text hit testing to map client pixels to Unicode
code-point boundaries. A left-button drag selects the range between its anchor and current point, including when the pointer moves outside the text itself. Windows IME composition updates are shown as temporary text replacing the current selection. `text()` continues to return the committed value while composition is active. A result string commits through the same replacement rule as keyboard input, then advances the caret. A composition update does not change the committed value. Focus loss, system cancellation, `set_text()`, or `set_selection()` discards an uncommitted composition. The backend processes an IME result before a new composition preview when both arrive in one message.

On Windows, `copy_selection()` and `cut_selection()` use `CF_UNICODETEXT`. `paste()` reads the same format and replaces the current selection. Clipboard access runs on the owning UI thread. An empty selection makes copy and cut succeed without changing the value. Clipboard ownership or format failures return `WINDOW_OPERATION_FAILED`.
X11 uses the `CLIPBOARD` selection for text, up to 1 MiB. Copy, cut and paste
require an attached field. Ctrl+C, Ctrl+X and Ctrl+V invoke the same operations
from a focused editor. A successful keyboard cut or paste that changes the
text calls `on_text_edited()`. Direct clipboard methods remain silent.
Invalid clipboard text, including embedded NUL, cannot be copied or cut. If
copying fails, cut preserves the value and selection. An absent selection
owner or a timed-out paste returns `WINDOW_OPERATION_FAILED`. Native IME
composition is unavailable on X11.

Successful value changes create local history entries. `undo()` and `redo()` synchronously restore the value and selection on the owning UI thread. An empty history returns `INVALID_STATE`. A new value change clears the redo branch. Ctrl+Z and Ctrl+Y dispatch the same operations. History allocation failure does not reject the underlying edit, so an individual change may have no history entry.

## Verification

- On Windows, [`test/navigation.cpp`](../test/navigation.cpp) covers whole-value selection, Unicode boundaries, reverse extension, function and keypad key separation, and selection during IME composition without clipboard access.
- On Windows, [`test/actions.cpp`](../test/actions.cpp) covers focused Enter and Escape, modifiers, repeats, composition phases and silent resets without native clipboard access.
- On Windows, [`test/edited.cpp`](../test/edited.cpp) covers notification count and order, text returned from a callback or worker thread, active and pending composition previews, and unchanged writes. It runs without accessing the native clipboard.
- [`test/text.cpp`](../test/text.cpp) covers detached writes, UTF-8 validation, selection, unchanged history, and resetting both history stacks between records.
- On Windows, [`test/lifecycle.cpp`](../test/lifecycle.cpp) covers a value set before attachment, a worker-thread update while attached, keyboard input, selection, clipboard failure handling, IME cancellation, and value preservation after detachment.
- On Windows, [`test/button_connection.cpp`](../test/button_connection.cpp) derives a button that stores a typed `TextEdit&`, reads the field from its click callback, and verifies the callback runs on the owner UI thread without an untyped application pointer.
- On X11, [the native test](../test/x11_native.cpp) uses a private Xvfb
  display to check keyboard routing, submission, cancellation, Unicode
  selection, scrolling, editing history, callbacks and observation.
- The [X11 clipboard test](../test/x11_clipboard.cpp) starts a separate Xvfb
  instance and covers clipboard exchange between windows, silent API calls,
  keyboard callbacks, undo and rejected cut.

Candidate-window placement and richer IME attributes remain separate work.
