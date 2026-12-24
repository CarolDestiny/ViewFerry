# Dialog lifecycle

**English** · [简体中文](zh/README.md)

`view_ferry::Dialog` tracks the lifetime and result of application-provided
dialog content. `construct(owner, mode)` borrows a ready `MainWindows` owner.
Keep the owner alive and wait for dialog operations to finish before destroying
either object. The application supplies any native content.

- `open()` calls `on_open()` on the invoking thread. In `MODELESS` mode it
  returns after opening. In `MODAL` mode it waits for the close result.
  Calling modal `open()` on the owner UI thread returns `SELF_JOIN`.
- An already open dialog accepts another `open()`. Opening again during a
  transition or after closure returns `INVALID_STATE`. Use `construct()` to
  start another lifetime after a close or failure.
- `close(result)` records a completed dialog's result and runs `on_close()`
  on the invoking thread. While `on_open()` is running, the first close is
  queued and runs on the opening thread after successful initialization.
  Initialization failure discards the queued close.
- `join()` waits until the close callback finishes. It returns `SELF_JOIN`
  when invoked from a dialog callback or the owner UI thread during a transition.
  `result(out)` preserves its output while a close result is unavailable.

Native modal input blocking and focus trapping belong to the application
while the module supplies this lifecycle.
