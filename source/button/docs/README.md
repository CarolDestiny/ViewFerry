# Button API

**English** · [简体中文](zh/README.md)

`view_ferry::Button` is a custom `Control` child window. It interprets raw mouse and keyboard input and raises a semantic click. Its visual style is private to the platform backend; applications use text, `on_click()` and `on_cancel()`.

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/button.hpp>`](../include/view_ferry/button.hpp) | `view_ferry` | [`ViewFerry::button`](../CMakeLists.txt) |

## Minimal API

The label starts empty. `ErrorCode set_text(const std::string& text) noexcept` sets it. `ErrorCode text(std::string& result) const noexcept` reads it, leaving the output unchanged on failure.

Buttons follow the ownership and queue rules of [Control](../../control/docs/README.md) and cannot be copied or moved. Windows borrow buttons. Migration preserves the label and cancels presses. Stale requests and synchronous calls from another window UI thread return `INVALID_STATE`. Shutdown can return `WINDOW_CLOSING`. Do not destroy the button inside its callback.

The owning window rejects a synchronous `close()` request while a button callback is active with `INVALID_STATE`. Let the callback return before shutting down the window.

`set_text()` and `text()` use UTF-8. Invalid UTF-8 is rejected with `INVALID_ARGUMENT`, preserving the previous label. Allocation failures return `OUT_OF_MEMORY`. Empty text is allowed. Text can be set before attachment; after attachment, writes and queries synchronously run on the owning window thread. UI-thread calls use the same queue and may reenter.

When the parent exposes its observation stream, the button publishes its label as the logical `text` property. The initial label is published during attachment, and later changes are published after the value has been accepted. Replaying this property changes observer state only and never invokes `on_click()`.

Each completed mouse or keyboard activation publishes the `click` action before `on_click()` runs. The action is a record of the local user event. Applying the record on an observer never calls the application callback.

`ButtonClickEvent::source` distinguishes `MOUSE`, `KEYBOARD`, `CONTROLLER` and
`AGENT`. The callback runs on the owning UI thread. Local activation clears
the press and releases capture first. A [host-authorized click](../../../docs/protocol/observation_interaction.md)
records one `click` and calls the same `on_click()` without moving focus or
synthesizing input. A confirmed replay never enters the callback again.

The Windows backend draws the default button with Direct2D and DirectWrite.
Override `void on_click(const ButtonClickEvent& event) noexcept` for actions.
The event is borrowed until the callback returns.

Escape while focused clears any press and calls the protected
`void on_cancel() noexcept` on the owning UI thread. Releasing the old key
or mouse button cannot activate the control. Shift, Ctrl, events marked
as repeats and, on Windows, Alt and Windows-key combinations skip the
callback. Automatic cleanup on focus loss or disable only clears the press.

## Activation rules

| Input | Result |
| --- | --- |
| Left press and release inside | One mouse click |
| Press inside and release outside | No click |
| Press, leave, re-enter, release inside | One mouse click |
| Right or middle button | No click |
| Space or Enter key-down and matching key-up while focused | One keyboard click |
| Key auto-repeat | No additional click |
| Capture loss, `WM_CANCELMODE`, focus loss, hide, disable, detach, or window close during a press | Cancel; no click |

An unrelated key-up cannot complete a press. Keyboard activation is canceled if the button loses focus before the matching release, even if it regains focus first. Repeated physical mouse clicks each produce a distinct callback.

## Example

Link `ViewFerry::button` and `ViewFerry::main_windows`. Click or press Space or Enter in the window. Press Enter in the console to end this sample.

```cpp
#include <cstdio>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>

class SaveButton final : public view_ferry::Button {
private:
    void on_click(const view_ferry::ButtonClickEvent& event) noexcept override {
        std::puts(event.source == view_ferry::ButtonClickSource::MOUSE
                      ? "Mouse"
                      : "Keyboard");
    }
};

int main() {
    SaveButton button;
    view_ferry::MainWindows window;
    constexpr auto OK = view_ferry::ErrorCode::SUCCESS;
    if (button.set_text("Save") != OK || button.set_size({120, 40}) != OK ||
        window.construct() != OK || window.attach(button) != OK ||
        window.show() != OK || button.focus() != OK) {
        return 1;
    }
    std::getchar();
    return window.destruct() == OK ? 0 : 1;
}
```

[`examples/button_demo.cpp`](../../../examples/button_demo.cpp) creates a window with one button. Mouse, Space and Enter activation update the label and print the input source.

## Verification

[`test/text.cpp`](../test/text.cpp) covers UTF-8, empty text, invalid sequences and failed-update preservation. On Windows, [`test/interaction.cpp`](../test/interaction.cpp) drives a real child HWND and covers mouse capture, focus, key repeat, cancellation, callback reentry, queued input, migration and parent close. [`test/shutdown_callback.cpp`](../test/shutdown_callback.cpp) verifies that a callback attempting to close its active owner is rejected safely and the runtime can still be destructed.
