# ViewFerry work state

**English** · [简体中文](zh/work_state.md)

[Project home](../README.md) · [Roadmap](plan.md) · [Contributing](CONTRIBUTING.md)

This page is the recovery point for continuous development. Update it at the end of each focused work unit and before compressing a conversation. The repository and the latest verified commit are the source of truth for code.

## Current work unit

- **Work unit** — W0, establish the continuous development baseline
- **Branch** — `feature/continuous-development`
- **Base commit** — `5724aa4 Render default buttons with Direct2D`
- **Status** — Baseline recorded. The next unit is the observable two-window lifecycle demo.
- **Owner** — ViewFerry maintainers

## Completed in this unit

- Created the long-lived `feature/continuous-development` branch from the verified button baseline.
- Reconfigured and built the Debug preset on Windows.
- Ran the complete Debug test set successfully.
- Added this recovery record and its Simplified Chinese counterpart.

## Verification

Environment details for this check:

- OS — Windows
- Build preset — `debug`
- Generator — Ninja
- Result — 9 of 9 tests passed
- Command — `cmake --preset debug && cmake --build --preset debug && ctest --preset debug --output-on-failure`

The check covers the drawing, control, main window, button, and C++11/C++17 toolchain tests that are currently registered. It does not prove the interactive demos or any future remote behavior.

## Known limitations

- The first release remains a local Windows GUI library.
- The two-window acceptance demo has not been implemented yet.
- Text editing, layout, remote state synchronization, remote actions, and agent access remain roadmap work.
- No compatibility claim is made for a compiler or platform that has not been tested in the current work unit.

## Next work unit

Implement and verify the minimal two-window lifecycle behavior from Stage 1 of the [roadmap](plan.md). The acceptance check must show two independent Win32 UI threads, independent close and join behavior, and a caller that remains free to continue its own work.

Before closing that unit, record the exact commands, test output, thread observations, failure paths, and the next single work item here and in the Chinese page.

## Work unit protocol

1. Start from the branch and commit recorded above.
2. Read this page, the roadmap, and the module documents involved in the unit.
3. Change one observable behavior or one supporting artifact.
4. Run the smallest relevant checks, then run the full registered test set when the change is ready.
5. Commit focused changes and push the continuous development branch.
6. Update both language versions of this page with the result, limitations, and one next work item.

