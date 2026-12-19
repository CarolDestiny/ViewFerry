# ViewFerry work state

**English** · [简体中文](zh/work_state.md)

[Project home](../README.md) · [Roadmap](plan.md) · [Contributing](CONTRIBUTING.md)

This page is the recovery point for continuous development. Update it at the end of each focused work unit and before compressing a conversation. The repository and the latest verified commit are the source of truth for code.

## Current work unit

- **Work unit** — W5, verify user-initiated close and join cleanup
- **Branch** — `feature/continuous-development`
- **Base commit** — `621d3aa Add repeated main window lifecycle regression`
- **Status** — User-initiated close coverage is implemented and passes Debug and Release. A posted `WM_CLOSE` destroys the native window, leaves the runtime queryable until `destruct()`, and permits a subsequent construction.
- **Owner** — ViewFerry maintainers

## Completed in this unit

- Added `main_windows.two_windows` under the main_windows module.
- Constructed two windows from a worker thread while the caller continued its own counter.
- Verified distinct UI thread IDs, independent closure, continued visibility operations on the second window, and clean destruction of both runtimes.
- Added `view_ferry_two_windows_demo`, which prints the caller counter, reports both lifecycle states, closes the first window, keeps reporting the second, and then cleans up.
- Added synchronous `set_title()` and `title()` operations with UTF-8 conversion, invalid-input handling, and module documentation in both languages.
- Verified title reads and writes from the caller thread and from a control callback running on the window's UI thread.
- Added `main_windows.repeated_lifecycle`. It runs 12 groups of three windows, checks that every group leaves no registered ViewFerry window, and records 36 distinct UI thread IDs.
- Recorded one Debug run with user objects `1 -> 2`, GDI objects `0 -> 9`, and committed bytes `1,241,088 -> 2,084,864`. The Release run reported user objects `1 -> 2`, GDI objects `0 -> 9`, and committed bytes `1,253,376 -> 2,072,576`.
- The resource sample shows a one-time increase in this process. It is an observation only and does not establish a leak or a stable resource budget.
- Added `main_windows.user_close`. It records the native UI thread, posts `WM_CLOSE`, checks the `CLOSING` state and the rejected title update, then verifies `destruct()` joins the UI thread and the same object can construct again.
- Reconfigured and built both Debug and Release presets on Windows.

## Verification

Environment details for this check:

- OS — Windows
- Build presets — `debug`, `release`
- Generator — Ninja
- Result — 12 of 12 tests passed in each preset
- Commands — `cmake --preset debug`, `cmake --build --preset debug`, `ctest --preset debug --output-on-failure`, and the corresponding `release` commands

The check covers the drawing, control, main window, button, and C++11/C++17 toolchain tests that are currently registered. It does not prove the interactive demos or any future remote behavior.

## Known limitations

- The first release remains a local Windows GUI library.
- The automated two-window, repeated lifecycle, and user-close checks exist. The interactive demo has a build check, but its manual window observations are still open.
- The stress test records process resource changes but does not yet separate one-time runtime allocation from sustained growth or set a resource budget.
- Creation-failure injection and recovery are not covered yet.
- Window titles are currently the only top-level text property. Position, size, DPI behavior, and font metrics remain open work.
- Text editing, layout, remote state synchronization, remote actions, and agent access remain roadmap work.
- No compatibility claim is made for a compiler or platform that has not been tested in the current work unit.

## Next work unit

Add a controlled window-creation failure seam for tests. Verify the returned error code, UI thread cleanup, and successful construction after the failure is removed.

Before closing that unit, record the exact commands, test output, thread observations, failure paths, and the next single work item here and in the Chinese page.

## Work unit protocol

1. Start from the branch and commit recorded above.
2. Read this page, the roadmap, and the module documents involved in the unit.
3. Change one observable behavior or one supporting artifact.
4. Run the smallest relevant checks, then run the full registered test set when the change is ready.
5. Commit focused changes and push the continuous development branch.
6. Update both language versions of this page with the result, limitations, and one next work item.

