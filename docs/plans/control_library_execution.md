# Control library execution plan

**Status** · Active implementation plan
**Base commit** · `5dea6ea Prepare repository for control library phase`
**Roadmap** · [Control library plan](control_library.md)

This document turns the accepted control library design into small work units
that can be implemented and reviewed independently. The root maintainer owns
integration, acceptance, and the final branch update.

## Working rules

- Keep every public module independent from Win32 and Direct2D types.
- Keep public functions `noexcept` and return `view_ferry::ErrorCode` where an
  operation can fail.
- Preserve C++11 as the public baseline and check C++17 as a second language
  mode.
- Keep the existing borrowed control attachment model until a separate
  ownership decision is recorded.
- Add a module to `source/CMakeLists.txt` only after its public header, target,
  tests, and bilingual documentation are ready.
- Each work unit ends with focused tests, Debug and Release tests, a clean
  review of public headers, and an update to `docs/work_state.md` and its
  Chinese counterpart.

## Phase 1 work units

## Current execution status

- [x] VF-01 model contract and implementation
- [x] VF-02 ProgressBar extraction
- [ ] VF-03 Control tree seam investigation
- [x] VF-04 source-tree integration and Debug/Release acceptance

### VF-01 · Model contract and implementation

**Owner** · Model track
**Dependencies** · `ViewFerry::error` only

Deliver a public model module with these seams:

- shared `ModelRevision`, `ModelChange`, and `ModelObserver` types
- movable `ModelSubscription` with safe cancellation
- editable `MutableValueModel` for boolean, integer, real, and text values
- editable `MutableItemModel` for keyed display items
- monotonic revisions, no revision on failed or identical writes
- history queries that preserve every logical change
- callbacks invoked after commit and outside the model mutex

The module must compile when its public headers are included without any
control, window, renderer, or observation header. Tests cover value and item
operations, failed mutations, subscription cancellation, history, and
concurrent writers.

### VF-02 · ProgressBar extraction

**Owner** · Foundation controls track
**Dependencies** · existing `Control` and the download demo

Promote the demo progress bar into `source/progress_bar` with a public range
and value API. Keep the initial range `0..100`, reject invalid ranges, preserve
state on failed requests, and provide a Direct2D paint implementation that
handles empty, full, and narrow bounds. The download demo will consume the
public module after the module passes its focused tests.

### VF-03 · Control tree seam investigation

**Owner** · Root maintainer
**Dependencies** · current `Control` and `MainWindows` internals

Before adding `Panel` or `ScrollView`, document and test the existing borrowed
attachment rules. The first increment will cover parent and child attachment,
detachment ordering, focus traversal boundaries, and requests arriving during
detachment. No public ownership transfer is introduced in this increment.

### VF-04 · Integration gate

**Owner** · Root maintainer
**Dependencies** · VF-01 and VF-02

Register completed modules in the source tree, add public-header probes, update
English and Chinese module indexes, and migrate the download demo to the public
ProgressBar. Run the smallest focused tests first, then the full Windows Debug
and Release suites. Linux remains a separate environment check because the
current cached Linux presets point to an unavailable `/mnt/d` path in this
shell.

## Acceptance gate for Phase 1

Phase 1 is complete when all of the following are true:

1. A C++11 translation unit can include each new public header independently.
2. Model writes from worker threads commit one ordered revision per logical
   mutation and never call observers while holding the model mutex.
3. Subscription cancellation and model destruction do not call a detached
   observer.
4. ProgressBar can be set, queried, attached, painted, and detached without
   exposing backend types.
5. Existing Button, TextEdit, MainWindows, and observation tests remain green.
6. Debug and Release CTest pass, public documentation links resolve, and the
   branch is clean before push.

## Follow-up order

After this gate, implement `Label` and `Separator`, then form controls, then
composition controls. `Panel` and `ScrollView` wait until VF-03 has a tested
child and focus seam. Menus, dialogs, and model-backed list controls wait until
the item model has been exercised by a real public control.
