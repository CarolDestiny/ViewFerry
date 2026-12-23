# Dialog contract

`ViewFerry::Dialog` is a lifecycle contract for a window owned by a
`MainWindows` runtime. The dialog keeps a borrowed reference to its owner. The
owner must outlive the dialog and the dialog must be joined before either object
is destroyed.

`MODELESS` opens a window and returns immediately. `MODAL` opens the same kind
of window but `open()` waits for its close result when called from a non-owner
thread. Calls from the owner UI thread return `SELF_JOIN` when waiting would
re-enter the same message loop.

`close()` is synchronous from the caller's perspective. It posts a close
request to the owner UI thread, records the result, and runs `on_close()` on
that thread. `join()` waits for the dialog runtime to finish and is safe to call
more than once. A closing dialog rejects new content and action requests.

The first implementation must define these lifecycle edges before adding
standard buttons or result helpers.

The current module implements the backend-independent lifecycle and result
state. It does not create a second native HWND. `on_open()` and `on_close()`
run on the thread that invokes the corresponding Dialog operation until
MainWindows exposes a general UI-command callback seam.

- `construct()` binds one owner and one mode. Reconstructing an open dialog
  returns `INVALID_STATE`.
- `open()` is idempotent only while the dialog is already open. Repeated calls
  after close return `INVALID_STATE`.
- `close()` may be called by an owner callback and must use the existing queued
  request boundary.
- `result()` preserves its output on failure and returns `INVALID_STATE` before
  a result exists.
- `join()` never destroys the owner window and never runs application callbacks
  on the caller thread.

Modal policy, focus trapping, and remote agent access remain host policies.
Dialog code only exposes lifecycle and result state.
