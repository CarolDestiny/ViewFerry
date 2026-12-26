# ComboBox

**English** · [简体中文](zh/README.md)

`view_ferry::ComboBox` is a single-line choice control with an optional text
editor. Include [view_ferry/combo_box.hpp](../include/view_ferry/combo_box.hpp)
and link `ViewFerry::combo_box`.

## API index

- [Items and selection](#items-and-selection) configures the choices and reads
  or changes the selected index.
- [Editable text](#editable-text) enables free-form input and reads or writes
  the displayed text.
- [User edits](#user-edits) reports explicit choices and text edits.
- [Interaction](#interaction) describes the Win32 keyboard and pointer behavior.

## Usage notes

Public value calls are synchronous and may be called from application threads.
They use the control's detached lock or the owning window thread after
attachment. Detach a borrowed control before destroying it. A failing getter
leaves its output argument unchanged. A successful setter applies the value by
the time it returns. Painting follows on the window thread.

## Items and selection

```cpp
static constexpr std::size_t NO_SELECTION = static_cast<std::size_t>(-1);
ErrorCode set_items(const std::vector<std::string>& items) noexcept;
ErrorCode items(std::vector<std::string>& result) const noexcept;
ErrorCode set_current_index(std::size_t index) noexcept;
ErrorCode current_index(std::size_t& result) const noexcept;
```

A new ComboBox has no items or selection. `set_items()` copies validated UTF-8
items. A previously selected index is kept if it still exists, moved to the
last item if it is out of range, or cleared if the new list is empty. The
displayed text follows the selected item. With no selection, an editable
ComboBox keeps its free-form text when the list changes.

`set_current_index()` copies an item's text into the field. Pass
`NO_SELECTION` to clear both the index and the text. An out-of-range index or
invalid UTF-8 returns `INVALID_ARGUMENT`. A failed allocation can return
`OUT_OF_MEMORY`.

## Editable text

```cpp
ErrorCode set_editable(bool editable) noexcept;
ErrorCode is_editable(bool& editable) const noexcept;
ErrorCode set_text(const std::string& text) noexcept;
ErrorCode text(std::string& result) const noexcept;
```

Editing is off by default. `set_text()` returns `INVALID_STATE` in read-only
mode. In editable mode, it accepts valid UTF-8 and returns `INVALID_ARGUMENT`
for invalid UTF-8 or `OUT_OF_MEMORY` if the copy fails. Programmatic text writes
and interactive edits select the first exact item match. Free-form text uses
`NO_SELECTION`. Changing the editable flag preserves the displayed value.

## User edits

```cpp
virtual void on_selection_edited(std::size_t index) noexcept;
virtual void on_text_edited(const std::string& text) noexcept;
```

Override these protected callbacks for local Windows input. The window
thread calls them after committing the change and its observation fields.
Choosing a different row through the menu or arrow keys calls
`on_selection_edited` once. Typing, deleting or committing composition text
calls `on_text_edited` once when the displayed text changes. An exact match
can update the index during typing. Only the text callback runs in that case.

The UTF-8 argument remains valid for this callback even if it calls
`set_text` again. Copy it to retain it. No business callback runs on
initialization, programmatic updates, an unchanged choice, cancelled input
or a composition preview. Rebuild derived controls with the updated header.

## Interaction

- In read-only mode, click the field or press Space, Enter, or F4 to open the
  list. The four arrow keys move through the choices.
- In editable mode, click to place the caret, drag or hold Shift to select
  text, and use Left/Right, Home/End, Backspace, or Delete to edit.
  Ctrl+A selects the entire field. Ctrl+C/X/V use the plain-text clipboard.
  Paste takes the first line up to a control character. Win32 text
  composition previews in the field and commits through the same editing path.
- The arrow button and F4 open the list in editable mode. Up/Down move through
  the choices when text composition is inactive. In either mode, keyboard
  arrows wrap between the first and last items.
- Choosing an item in the popup updates the index and text together. Escape or
  clicking away cancels the popup. Changing the item snapshot or disabling the
  control dismisses an open popup before its result can change the value.

## Example

```cpp
#include <view_ferry/combo_box.hpp>

view_ferry::ErrorCode prepare_mirror(view_ferry::ComboBox& mirror) {
    auto result = mirror.set_items({"Primary", "Mirror A", "Mirror B"});
    if (result != view_ferry::ErrorCode::SUCCESS) {
        return result;
    }
    result = mirror.set_editable(true);
    if (result != view_ferry::ErrorCode::SUCCESS) {
        return result;
    }
    return mirror.set_current_index(0);
}
```

The field starts on `Primary` and also accepts a custom mirror name.
