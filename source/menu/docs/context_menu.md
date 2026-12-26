# ContextMenu

**English** · [简体中文](zh/context_menu.md)

`view_ferry::ContextMenu` opens a native Windows menu next to a position in a
control. The application decides when to open it and handles the selected
command. Include [view_ferry/context_menu.hpp](../include/view_ferry/context_menu.hpp)
and link `ViewFerry::menu`.

## API

| Function | Behavior |
| --- | --- |
| `ContextMenu::show(anchor, position, items, selected_id)` | Open one popup and wait for the selected command or dismissal. |

## Calling contract

Call from a mouse or keyboard callback on the anchor's owning UI thread. The
anchor must be attached, visible, and enabled, as must its window and any
ancestors. Pass the opening position in the anchor's client pixels. For
keyboard input, choose a local position near the relevant content. Keep the
anchor and output string alive until the function returns.

The menu uses a snapshot of the entries. Each item needs a unique, nonempty
UTF-8 ID. Commands support UTF-8 labels without embedded NUL bytes. An
ampersand in a label is displayed literally. Set `enabled` to false on
unavailable commands, and use `checked` to display a check mark.
`MenuItemKind::SEPARATOR` requires both flags to be false. This API supports
one level of `COMMAND` and `SEPARATOR` entries.

The native menu runs a modal loop on the same UI thread. The callback waits
until tracking ends, and the loop processes other queued window and control
requests in the meantime. Keep reentrant callbacks in mind when handling the
result. Do not open a popup during layout, from another thread, or while a
native menu or window move/size loop is active. A call from a worker uses the
anchor's normal synchronous dispatch path and is rejected on its UI thread.

## Results and shutdown

- On `SUCCESS`, `selected_id` contains the chosen enabled command ID. An
  empty result means the menu returned without a command, for example after
  Escape or after the anchor or one of its ancestors was hidden or disabled.
  Win32 also reports a tracking error as no command after the menu starts.
- An empty list, duplicate IDs, invalid text, or an unsupported item kind
  returns `INVALID_ARGUMENT`.
- A detached, disabled, or hidden anchor, a wrong-thread call, an active
  modal loop, or a backend without native context menus returns
  `INVALID_STATE`.
- An allocation failure returns `OUT_OF_MEMORY`. Failure to prepare the
  native popup or its position returns `WINDOW_OPERATION_FAILED`.
- A request interrupted before dispatch by window shutdown may return
  `WINDOW_CLOSING`. All errors leave `selected_id` unchanged.
- During menu tracking, `MainWindows::close()` dismisses the menu and
  returns `INVALID_STATE` while the callback owns the control. Retry close
  after the callback returns. See [window lifecycle](../../main_windows/docs/README.md).

## Example

```cpp
#include <utility>
#include <view_ferry/context_menu.hpp>

class Message : public view_ferry::Control {
public:
    explicit Message(std::vector<view_ferry::MenuItem> items) noexcept
        : items_(std::move(items)) {}

protected:
    void on_mouse_up(const view_ferry::MouseEvent& event) noexcept override {
        if (event.button == view_ferry::MouseButton::RIGHT) {
            show_menu(event.position);
        }
    }

    void on_key_down(const view_ferry::KeyEvent& event) noexcept override {
        constexpr unsigned int APPLICATIONS_KEY = 0x5D;
        if (event.key == APPLICATIONS_KEY && !event.repeat) {
            show_menu({8, 8});
        }
    }

private:
    void show_menu(view_ferry::ControlPosition position) noexcept {
        std::string selected;
        if (view_ferry::ContextMenu::show(*this, position, items_, selected) ==
                view_ferry::ErrorCode::SUCCESS &&
            selected == "details") {
            // Open the details view.
        }
    }

    std::vector<view_ferry::MenuItem> items_;
};
```

Build the item list before attaching the control. For example, set a
`MenuItem` ID to `details` and its label to `Show details`, then pass the list
with that item to `Message`.

The inline [Menu](README.md) control stays in the window layout and uses
its own action callback. ContextMenu returns a command ID directly.
