# Dialog API

**English** · [简体中文](zh/README.md)

`view_ferry::Dialog` tracks the lifetime and result of application-provided
dialog content. The application supplies any native content and manages modal
input blocking and focus.

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/dialog.hpp>`](../include/view_ferry/dialog.hpp) | `view_ferry` | [`ViewFerry::dialog`](../CMakeLists.txt) |

## API index

| API | Purpose |
| --- | --- |
| [`Dialog`](#construction) | Manage application-provided content |
| [`DialogMode` / `construct()`](#construction) | Select a mode and initialize a lifetime |
| [`open()` / `on_open()`](#opening) | Initialize the content and optionally wait for closure |
| [`close()` / `on_close()`](#closing) | Record a result and run cleanup |
| [`DialogResult` / `join()` / `result()` / `DialogState` / `state()`](#completion-and-status) | Wait for cleanup and query the result or current state |

## API reference

### Construction

`construct(MainWindows& owner, DialogMode mode)` borrows a ready owner and
resets the dialog to `EMPTY`. The accepted modes are `MODELESS` and `MODAL`.
Use `construct()` again to start another lifetime after closure or failure.
It returns `INVALID_STATE` if the owner is unready or the previous lifetime
still has active work. Keep both objects alive until all dialog calls and
callbacks have returned.

### Opening

`open()` calls the protected `on_open()` on the invoking thread and returns
its error if initialization fails. In `MODELESS` mode it returns after
opening. In `MODAL` mode it waits until the close callback finishes. A modal
open that would block on the owner's UI thread returns `SELF_JOIN`.
Calling `open()` while already open succeeds. Opening before construction,
during a transition or after closure returns `INVALID_STATE`.

### Closing

`close(const DialogResult& result)` records the result and invokes the
protected `on_close(result)` on the calling thread. While `on_open()` runs,
the first close request is queued. After successful initialization, the
opening thread runs the close callback. Initialization failure discards the
queued close. Calling `close()` before opening, after closure begins or again
while a close is queued returns `INVALID_STATE`.

### Completion and status

- `join()` waits for the close callback to finish. It returns `SELF_JOIN` if
  waiting would block a dialog callback or the owner UI thread. It returns
  `INVALID_STATE` if the lifetime is empty or if opening failed.
- `result(DialogResult& out) const` copies the recorded result, which contains
  an application-defined integer `code` and a Boolean `accepted` flag. It
  returns `INVALID_STATE` and preserves `out` until the result is available.
  The result can be available while `on_close()` is still running. Use
  `join()` when cleanup must have finished.
- `state() const` returns the current `DialogState`. If allocation of the
  internal state failed, `state()` returns `FAILED` and operations returning
  `ErrorCode` report `OUT_OF_MEMORY`.

## Example

This example opens a modeless dialog and accepts it programmatically. An
interactive application can invoke `close()` from its own event handler.

```cpp
#include <view_ferry/dialog.hpp>
#include <view_ferry/main_windows.hpp>

int main() {
    using view_ferry::Dialog;
    using view_ferry::DialogMode;
    using view_ferry::DialogResult;
    using view_ferry::ErrorCode;
    using view_ferry::MainWindows;

    MainWindows owner;
    Dialog dialog;
    if (owner.construct() != ErrorCode::SUCCESS ||
        dialog.construct(owner, DialogMode::MODELESS) != ErrorCode::SUCCESS ||
        dialog.open() != ErrorCode::SUCCESS) {
        return 1;
    }

    DialogResult accepted;
    accepted.accepted = true;
    if (dialog.close(accepted) != ErrorCode::SUCCESS ||
        dialog.join() != ErrorCode::SUCCESS) {
        return 1;
    }

    DialogResult result;
    if (dialog.result(result) != ErrorCode::SUCCESS || !result.accepted) {
        return 1;
    }
    return 0;
}
```

The [lifecycle test](../test/lifecycle.cpp) also exercises modal waits and
close requests made during opening.
