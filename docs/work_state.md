# ViewFerry work state

**English** · [简体中文](zh/work_state.md)

[Project home](../README.md) · [Roadmap](plan.md) · [Contributing](CONTRIBUTING.md)

This page is the recovery point for continuous development. Update it at the end of each focused work unit and before compressing a conversation. The repository and the latest verified commit are the source of truth for code.

## Current work unit

- **Work unit** — W1, verify independent two-window lifecycles
- **Branch** — `feature/continuous-development`
- **Base commit** — `28ccfa0 Document continuous development work state`
- **Status** — The automated two-window acceptance test is implemented and passes in Debug and Release.
- **Owner** — ViewFerry maintainers

## Completed in this unit

- Added `main_windows.two_windows` under the main_windows module.
- Constructed two windows from a worker thread while the caller continued its own counter.
- Verified distinct UI thread IDs, independent closure, continued visibility operations on the second window, and clean destruction of both runtimes.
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
- The automated two-window lifecycle check exists. The interactive acceptance demo and recorded thread observations remain open.
- Text editing, layout, remote state synchronization, remote actions, and agent access remain roadmap work.
- No compatibility claim is made for a compiler or platform that has not been tested in the current work unit.

## Next work unit

Add the interactive two-window example from Stage 1 of the [roadmap](plan.md). It should print a counter while two windows are open, close one window, show that the other remains responsive, and then shut down both runtimes with recorded results.

Before closing that unit, record the exact commands, test output, thread observations, failure paths, and the next single work item here and in the Chinese page.

## Work unit protocol

1. Start from the branch and commit recorded above.
2. Read this page, the roadmap, and the module documents involved in the unit.
3. Change one observable behavior or one supporting artifact.
4. Run the smallest relevant checks, then run the full registered test set when the change is ready.
5. Commit focused changes and push the continuous development branch.
6. Update both language versions of this page with the result, limitations, and one next work item.

