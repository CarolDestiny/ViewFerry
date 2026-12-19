# ViewFerry work state

**English** · [简体中文](zh/work_state.md)

[Project home](../README.md) · [Roadmap](plan.md) · [Contributing](CONTRIBUTING.md)

This page is the recovery point for continuous development. Update it at the end of each focused work unit and before compressing a conversation. The repository and the latest verified commit are the source of truth for code.

## Current work unit

- **Work unit** — W3, add synchronous window title access
- **Branch** — `feature/continuous-development`
- **Base commit** — `d821ef5 Add two-window lifecycle demo`
- **Status** — UTF-8 title access is implemented and passes Debug and Release. The automated checks cover worker-thread calls and calls from the owning UI thread.
- **Owner** — ViewFerry maintainers

## Completed in this unit

- Added `main_windows.two_windows` under the main_windows module.
- Constructed two windows from a worker thread while the caller continued its own counter.
- Verified distinct UI thread IDs, independent closure, continued visibility operations on the second window, and clean destruction of both runtimes.
- Added `view_ferry_two_windows_demo`, which prints the caller counter, reports both lifecycle states, closes the first window, keeps reporting the second, and then cleans up.
- Added synchronous `set_title()` and `title()` operations with UTF-8 conversion, invalid-input handling, and module documentation in both languages.
- Verified title reads and writes from the caller thread and from a control callback running on the window's UI thread.
- Reconfigured and built both Debug and Release presets on Windows.

## Verification

Environment details for this check:

- OS — Windows
- Build presets — `debug`, `release`
- Generator — Ninja
- Result — 10 of 10 tests passed in each preset
- Commands — `cmake --preset debug`, `cmake --build --preset debug`, `ctest --preset debug --output-on-failure`, and the corresponding `release` commands

The check covers the drawing, control, main window, button, and C++11/C++17 toolchain tests that are currently registered. It does not prove the interactive demos or any future remote behavior.

## Known limitations

- The first release remains a local Windows GUI library.
- The automated two-window lifecycle check exists. The interactive demo has a build check, but its manual window observations are still open.
- Window titles are currently the only top-level text property. Position, size, DPI behavior, and font metrics remain open work.
- Text editing, layout, remote state synchronization, remote actions, and agent access remain roadmap work.
- No compatibility claim is made for a compiler or platform that has not been tested in the current work unit.

## Next work unit

Add a repeated create and close stress check and record thread, handle, and memory observations for a group of windows.

Before closing that unit, record the exact commands, test output, thread observations, failure paths, and the next single work item here and in the Chinese page.

## Work unit protocol

1. Start from the branch and commit recorded above.
2. Read this page, the roadmap, and the module documents involved in the unit.
3. Change one observable behavior or one supporting artifact.
4. Run the smallest relevant checks, then run the full registered test set when the change is ready.
5. Commit focused changes and push the continuous development branch.
6. Update both language versions of this page with the result, limitations, and one next work item.

