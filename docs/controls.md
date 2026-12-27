# Control capabilities

**English** · [简体中文](zh/controls.md)

All 18 built-in controls below attach on Windows and [Linux X11](../source/main_windows/docs/linux_x11.md). The last column lists a binding input or a direct
API call. Compose controls in the application and subclass them for input
handling. Application threads can update the models while the user interacts
with the window.

| Control | Native backend | Purpose and callback | Data input |
| --- | --- | --- | --- |
| [Button](../source/button/docs/README.md) | Windows, X11 | Mouse and keyboard clicks with source, `on_cancel` on Escape | Label text |
| [Label](../source/label/docs/README.md) | Windows, X11 | Title, heading, body and muted text | Text |
| [CheckBox](../source/check_box/docs/README.md) | Windows, X11 | Boolean state, `on_toggled` and `on_cancel` | Checked state |
| [ProgressBar](../source/progress_bar/docs/README.md) | Windows, X11 | Bounded progress | Integer value |
| [TextEdit](../source/text_edit/docs/README.md) | Windows, X11 | Single-line UTF-8, Windows IME, undo, `on_text_edited`, `on_submit` and `on_cancel` | `select_all`, `reset_text` and caret-preserving feedback |
| [ComboBox](../source/combo_box/docs/README.md) | Windows, X11 | Editable text, drop-down, `on_selection_edited`, `on_text_edited`, `on_submit` and `on_cancel` | Keyed options and availability |
| [RadioButton](../source/radio_button/docs/README.md) | Windows, X11 | Group selection and `on_selected` | Checked state |
| [ToggleSwitch](../source/toggle_switch/docs/README.md) | Windows, X11 | Binary switch and `on_toggled` | Checked state |
| [Slider](../source/slider/docs/README.md) | Windows, X11 | Pointer drag, arrows, Home, End and `on_value_edited` | Integer value |
| [ListView](../source/list_view/docs/README.md) | Windows, X11 | Stable keys, `on_selection_changed` and F2 via `on_edit_requested` | `set_model`, `set_current_key` and `selection` with a revision |
| [Menu](../source/menu/docs/README.md) | Windows, X11 | Command IDs, separators, `on_action` | Flat command rows |
| [Image](../source/image/docs/README.md) | Windows, X11 | Premultiplied BGRA8 pixel buffer | `set_pixels` |
| [Separator](../source/separator/docs/README.md) | Windows, X11 | Horizontal or vertical rule | `set_orientation` |
| [Panel](../source/panel/docs/README.md) | Windows, X11 | Borrowed children, constraints and flow layout | `add_child` |
| [ScrollView](../source/scroll_view/docs/README.md) | Windows, X11 | One content control, scroll offset and vertical scrollbar | `set_content` |
| [TabView](../source/tab_view/docs/README.md) | Windows, X11 | Pages and `on_selection_edited` | `add_page`, `set_current_index` |
| [Toolbar](../source/toolbar/docs/README.md) | Windows, X11 | Borrowed controls with individual layout constraints | `add_item` |
| [StatusBar](../source/status_bar/docs/README.md) | Windows, X11 | Text with optional progress | Text and `set_progress` |

## Connecting controls

- [Model bindings](../source/binding/docs/README.md) can connect a single
  item model to ListView, Menu and ComboBox. Use unique nonempty UTF-8 keys
  free of NUL bytes. Pass the index and revision from one `ListSelection` to
  [`update_if_revision` or `remove_if_revision`](../source/model/docs/README.md)
  to avoid changing a different row after a reorder. A window callback can
  use `request_unbind()` to stop accepting model updates. Finish with
  `unbind()` on the application thread before releasing the borrowed objects.
- Form edit callbacks stay silent on programmatic writes. The ListView
  selection callback also covers changes caused by an explicit selection
  or a model refresh. The [Gallery](../examples/docs/README.md#control-gallery)
  uses this callback to update the available menu commands.
- The [viewer](../source/observation_view/docs/README.md) reconstructs 13
  built-in types. ListView, Menu, Image, TabView and ScrollView need a local
  painter or use the placeholder. Input is disabled by default. An interactive
  viewer requests clicks only for listed buttons. The [host](protocol/observation_interaction.md)
  rechecks every request. A registered painter can display
  [shared custom data](../source/control/docs/shared_control.md). Other types
  use placeholders.

## Windows, popups and custom drawing

[MainWindows](../source/main_windows/docs/README.md) starts an independent
thread for each top-level window. On both platforms, [ContextMenu](../source/menu/docs/context_menu.md)
shows a single level of commands at an anchor. [Dialog](../source/dialog/docs/README.md)
tracks opening, closure and results. The app supplies content and manages
modal input and focus.

Subclass [Control](../source/control/docs/README.md) and implement `on_draw`
for portable drawing. A Windows-specific [D2D1Control](../source/control/docs/d2d1_control.md)
can draw directly on a borrowed Direct2D target. On X11, use
[CairoControl](../source/control/docs/cairo_control.md) for a bounded native
context. Built-in controls keep their native default painters.
