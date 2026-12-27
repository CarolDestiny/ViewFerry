# ComboBox

**English** · [简体中文](zh/README.md)

`view_ferry::ComboBox` is a single-line choice control with an optional text
editor. Include [view_ferry/combo_box.hpp](../include/view_ferry/combo_box.hpp)
and link `ViewFerry::combo_box`.

## API index

- [Items and selection](#items-and-selection) configures the choices and reads
  or changes the selected index and item.
- [Editable text](#editable-text) enables free-form input and reads or writes
  the displayed text.
- [User edits](#user-edits) reports explicit choices and text edits.
- [Form keys](#form-keys) reports submit and cancel requests.
- [Interaction](#interaction) describes Windows and Linux X11 input.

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
ErrorCode set_options(const std::vector<ModelItem>& options) noexcept;
ErrorCode options(std::vector<ModelItem>& result) const noexcept;
ErrorCode selected_item(ModelItem& result) const noexcept;
ErrorCode set_current_index(std::size_t index) noexcept;
ErrorCode current_index(std::size_t& result) const noexcept;
```

A new ComboBox has no items or selection. `set_items()` copies validated UTF-8
items. A previously selected index is kept if it still exists, moved to the
last item if it is out of range, or cleared if the new list is empty. The
displayed text follows the selected item. If replacing the string list leaves
an editable ComboBox with no selection, its displayed text is preserved.

`set_current_index()` copies an item's text into the field. Pass
`NO_SELECTION` to clear both the index and the text. An out-of-range index or
invalid UTF-8 returns `INVALID_ARGUMENT`. A failed allocation can return
`OUT_OF_MEMORY`.

### Keyed options

`set_options()` validates and replaces the option list in a single control
request. A `ModelItem` key must be unique, nonempty, valid UTF-8. Display text
may be empty or repeated, and must be valid UTF-8. Keys and display text
cannot contain an embedded NUL.

When both lists use keys, the selection follows its key through reordering or
renaming. Removing or disabling the selected key clears its index and text.
Switching from an unkeyed list clears any index-based selection. In editable
mode, an unselected free-form value survives all list replacements, even if
its text matches a new option. `set_items()` switches back to the unkeyed
mode and applies its index-based rules. `options()` returns both modes'
current list as `ModelItem` values. In the unkeyed mode every key is empty
and every item is enabled. `items()` returns the display text in either mode.

`selected_item()` copies the current row, or returns `INVALID_STATE` and
preserves its output if there is no selection. A disabled index, invalid
key, or invalid text returns `INVALID_ARGUMENT`. A failed list replacement
preserves the control's option list, selection, and displayed value.
Observation properties retain their separate revisions. Replacing a list
cancels any popup and in-progress gesture without emitting a user callback.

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
and interactive edits select the first enabled item with exactly matching text.
Free-form text uses
`NO_SELECTION`. Changing the editable flag preserves the displayed value.

## User edits

```cpp
virtual void on_selection_edited(std::size_t index) noexcept;
virtual void on_text_edited(const std::string& text) noexcept;
```

Override these protected callbacks for local input on Windows or X11. The window
thread calls them after committing the change and its observation fields.
Choosing a different row through the menu or arrow keys calls
`on_selection_edited` once. Typing, deleting or committing composition text
calls `on_text_edited` once when the displayed text changes. An exact match
can update the index during typing. Only the text callback runs in that case.

The UTF-8 argument remains valid for this callback even if it calls
`set_text` again. Copy it to retain it. No business callback runs on
initialization, programmatic updates, an unchanged choice, cancelled input
or a composition preview.

## Form keys

```cpp
virtual void on_submit() noexcept;
virtual void on_cancel() noexcept;
```

The owning window thread invokes these protected callbacks on the focused,
enabled field. Enter requests submission in editable mode. Escape requests
cancellation in either mode. Both require an initial key press without
modifiers. While the dropdown is open, Enter and Escape operate on the
dropdown. While an input method is composing text, these keys are reserved
for the input method. Read-only Enter opens the dropdown.

A form key callback does not change the value or publish an observation
change. Override the callbacks to act on the form from the window thread.
Rebuild derived controls with the updated header.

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
  arrows wrap between the first and last enabled items and skip disabled rows.
- Choosing an item in the popup updates the index and text together. A disabled
  option is grayed out and cannot be selected. Escape or
  clicking away cancels the popup. Changing the item snapshot or disabling the
  control dismisses an open popup before its result can change the value.

Windows draws the field with Direct2D and opens a Win32 menu. X11 draws the
field with Cairo and Pango and opens a window-hosted list. Both support the
keyboard shortcuts above. On X11, Ctrl+C/X/V use the `CLIPBOARD` selection.
Native input-method composition is available on Windows.

The [X11 interaction test](../test/x11_native.cpp) uses a private Xvfb for
clipboard and keyboard input. It checks opening and selecting from the list,
Escape, option replacement, keyed selection and editable text callbacks.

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
