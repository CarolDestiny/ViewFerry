# ViewFerry work state

**English** · [简体中文](zh/work_state.md)

[Project home](../README.md) · [Roadmap](plan.md) · [Contributing](CONTRIBUTING.md)

This page is the recovery point for continuous development. Update it at the end of each focused work unit and before compressing a conversation. The repository and the latest verified commit are the source of truth for code.

## Current work unit

- **Work unit** — Windows and Linux desktop SDKs
- **Branch** — `feature/continuous-development`
- **Verified implementation** — `3ffda66`
- **Status** — The desktop samples and packages passed automated checks. Physical display and network acceptance remain open.
- **Owner** — ViewFerry maintainers

## Windows and Linux desktop SDKs

- Both backends render [18 controls](controls.md) and run the [Gallery](../examples/docs/README.md#control-gallery) and [download manager](../examples/docs/settings_download_demo.md). `a1e9a52` adds native [Cairo drawing](../source/control/docs/cairo_control.md) with bounded child contexts. `c476297` expands the [viewer](../source/observation_view/docs/README.md) to 13 types while keeping form inputs disabled. Custom drawing uses locally registered painters.
- Each [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/52062099265) configuration passed 160 default tests, 7 remote checks, 4 consumers, 8 rebuilt examples and the display probe. Each [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/52062099275) configuration passed 116 X11 tests, 60 portable tests, 4 consumers and 9 rebuilt examples. All six [drawing jobs](https://github.com/CarolDestiny/ViewFerry/actions/runs/52062099234) passed.
- [SDK evidence](measurements/desktop_sdk.md) tracks archive hashes, relinking, tests, sanitizer results and hardware requirements. The [packager](../toolchain/package_sdk/README.md) verifies every member. Run Windows UI tests on a dedicated machine or in CI. A private desktop can still play notification sounds. Linux input checks use Xvfb.

## Direct2D lifetime and SDK handoff

- [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/52053348232) passed 158 default tests, 7 remote checks, 4 consumers, 8 rebuilt examples and the display check in each configuration. [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/52053348246) passed 81 X11 and 60 portable tests, 4 consumers and 3 rebuilt examples each. [Drawing](https://github.com/CarolDestiny/ViewFerry/actions/runs/52053348280) passed on three platforms.
- The extracted packages exchanged roles between Windows and WSL on one computer. [Measurements](measurements/remote_station.md) include menu timing, Unicode linker paths, the optional Windows resource group and its memory tradeoff. All three factory and registration tests passed 15 times with MSVC and 12 times with GCC. Repeated Windows GUI runs now go to CI to keep notification sounds off the user's desktop.

## Task station and Windows SDK acceptance

- The [task station](../examples/docs/remote_station.md) connects Windows and Linux X11. The [measurement log](measurements/remote_station.md) separates application records, TLS traffic, host costs and known limitations. The example uses a local painter for the 32-sample chart. The default build has no network listener or TLS requirement.
- [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/52052097733) passed 157 default tests, seven separate remote checks, four installed consumers, eight rebuilt example checks and one rebuilt display tool per configuration. [Linux CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/52052097694) passed 81 X11 and 60 portable tests, four consumers and three rebuilt example checks per configuration. [Drawing](https://github.com/CarolDestiny/ViewFerry/actions/runs/52052097695) passed on all three systems. External SDK review passed 12/12 in both modes. Recompile consumers for the new public types and callback layout.
- The [display probe](../toolchain/display_check/README.md) captured out-of-bounds slider motion and release and continued painting during resize on an isolated desktop. Both screens were 120 DPI. The [field reader](../examples/text_edit_button_demo.cpp) echoes Unicode text in a label and the console on each activation.

## Adding downloads from the keyboard

- [The form](../examples/docs/settings_download_demo.md#add-a-task-from-the-keyboard) supports bidirectional Tab traversal, field validation, Enter and Escape. The tests distinguish menu input and composition from submission. Button, CheckBox and ComboBox gained virtual hooks. Rebuild derived controls with the SDK.
- [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/52043914435) passed 147/147, four installed consumers and seven rebuilt examples per configuration. [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/52043914424) passed 68 X11 and 58 portable tests per configuration. [Drawing](https://github.com/CarolDestiny/ViewFerry/actions/runs/52043914409) passed on all three systems. Independent Windows probes passed 38 checks in each of five runs per configuration on a private desktop. Composition used synthetic events.

## Showing background windows

- [`show_inactive()`](../source/main_windows/docs/README.md#show_inactive) opens a preview without requesting activation. The original `show()` and its 10 s stress test remain unchanged. The [private desktop comparison](measurements/windows_sdk.md#background-windows-and-private-desktop-diagnostics) separates window activation from drawing and readback.
- Both configurations passed [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51888265759) 145/145, [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51888265746) X11 68/68 and portable 58/58. [Drawing](https://github.com/CarolDestiny/ViewFerry/actions/runs/51888265801) passed on three systems. WSL ASan and UBSan passed 58/58. On a private desktop each GCC configuration passed 40 focused cases three times and 137/145 overall. Seven pixel readbacks and the regular window stress timeout remain open.
- Each relocated MSVC build passed 4 consumers, 6 installed demo checks, 6 rebuilt example checks and 12 independent probes. Four additional window cases passed five times per build. All 122 files in the extracted Release archive matched, including 45 public headers and 32 example files. A path with Chinese characters and spaces passed the 4 consumers and 6 rebuilt examples. No release tag was created.

## List editing and model delivery

- The [Gallery editor](../examples/gallery_list.hpp) uses `ListSelection` and conditional updates and removals. `ac47f58` preserves drafts across background edits. `9d9aa98` handles F2 and `3911af8` adds Unicode selection shortcuts. Rebuild clients for the new ListView and TextEdit virtual methods.
- `df7c27c` adds [two-step binding shutdown](../source/binding/docs/README.md#stopping-updates-from-a-window-callback). `28e09f2` fixes MSVC Debug failure injection during listener capture. `9d93b4b` reads only the requested model history suffix. See [measurements and SDK checks](measurements/windows_sdk.md#editing-while-a-task-runs).
- Both configurations passed [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51887162024) 142/142, [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51887161917) X11 67/67 and portable 58/58. [Drawing](https://github.com/CarolDestiny/ViewFerry/actions/runs/51887162002) passed on three systems. WSL ASan and UBSan passed 58/58. Each GCC build passed 36 focused cases three times and 134/142 on the private desktop. Seven readbacks failed and the 36-window test passed separately after the timeout.

## Editable controls and Gallery worker

- `87d66b8` adds keyed ComboBox options and TextEdit feedback that preserves the caret for equal text. [Control capabilities](controls.md) lists the Windows, X11 and read-only viewer scope. `8cb2352` maps Home and End to slider bounds.
- `38020aa` adds a [repeat start test](../examples/test/gallery_task.cpp) and uses steady-clock deadlines. [Extracted SDK verification](measurements/windows_sdk.md) includes all 121 files, three external runs, a separate task probe, 45 standalone public headers, a second extraction to a Chinese path with spaces and 12 independent review cases per MSVC configuration. The package is a local development build with no release tag.
- [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51883470144) passed 134/134, [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51883470076) 64/64 X11 and 55/55 portable per configuration. [Drawing](https://github.com/CarolDestiny/ViewFerry/actions/runs/51883470098) passed on all three systems. WSL ASan and UBSan passed 55/55. Each GCC build passed 21 focused cases three times and 126/134 in the full private desktop suite. Seven readbacks still fail. The 36-window test passes separately after exceeding the CTest timeout.

## Commands and background painting

- `2db98e9` rejects menu IDs with embedded NULs. `5a4a5b7` adds [item bindings](../source/binding/docs/README.md), `36054b2` checks the revision during row updates, and `66f1989` enables Rename and Remove only for a selected Gallery row. The popup test at `928047f` passed 150 Debug and 100 Release repeats. The original native highlight interruption was intermittent.
- `3dc15ac` fills plain Panel damage on the paint DC. [Eight panels](../toolchain/panel_probe/README.md) submitted a partial repaint in a median 0.171 ms, down from 0.566 ms. This does not measure frame pacing.
- [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51881136824) passed 129/129 per build. [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51881136764) passed 61/61 X11 and 52/52 portable. [Drawing](https://github.com/CarolDestiny/ViewFerry/actions/runs/51881136778) passed. WSL ASan and UBSan passed 52/52 after fixing the allocation fault test at `d1f3e6a`.
- GCC and MSVC passed four relocated consumers per configuration. MSVC checked 43 headers, both sets of six demo checks and 12 independent cases. All 118 files in the extracted Release archive matched. GCC on the private desktop passed 121/129 per build, with the same seven readbacks and lifecycle timeout.

## Form integration

- [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51879159241) passed 125/125 in Debug and Release. [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51879159265) passed 59/59 X11 and 50/50 portable in each. [Drawing](https://github.com/CarolDestiny/ViewFerry/actions/runs/51879159299) passed on three systems.
- Both fresh MSVC builds passed 4 installed consumers, 6 installed example checks, 6 rebuilt example checks and 12 independent review cases. The 116 files in the [Release archive](measurements/windows_sdk.md) matched the relocated installation. This is a development build.
- Local GCC passed 117/125 on each isolated desktop. Seven pixel readbacks and the 10 s lifecycle timeout remain. A separate Debug repeat failed to highlight row two in `combo_box.interaction`. Both full suites passed that case.

## Form callback checkpoint

- `9838e92` adds committed edits to TextEdit and ComboBox. The Windows backend releases its IME context before callbacks and discards stale previews after reentry. `ecec39d` adds Slider, CheckBox, RadioButton, ToggleSwitch and TabView notifications for user input. Setters and replay stay silent. A repeated drag with two distinct edits produced two observation revisions in place of 655.
- `90feb1c` connects the [Gallery controls](../examples/gallery_inputs.hpp) to a file and mirror preview, speed limit and scroll position. It replaces button context pointers with typed captures. The worker reads the speed atomically. The [integration test](../examples/test/gallery_inputs.cpp) sends directed messages to focused controls.
- GCC Debug and Release on isolated Windows desktops each passed 10/10 focused tests. Logs are `build/next-debug/checkpoint.log` and `build/next-release/checkpoint.log`. The prior full [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51877660764), [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51877660772) and [drawing](https://github.com/CarolDestiny/ViewFerry/actions/runs/51877660778) checks passed on `f2a7690`. Local private desktop results for that baseline were 110/118, with seven pixel checks and the lifecycle timeout outstanding.
- The `f0bd737` review ZIP predates these virtual interface changes. Do a fresh build before distributing or linking applications. No release tag. Physical capture, cross-monitor DPI and frame pacing remain unverified.

## Bounded transfers and local runtime fixes

- `fa6df1e`, `e03e874` and `479bb1c` bound [read-only transfers](protocol/observation_read_only.md) by count and frame bytes. A 2,079-revision backlog crossed a disconnect in batches of 1,024, 1,024 and 31. Both configurations passed [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51876557671) 115/115 and [Linux CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51876557635) 57/57 X11 and 48/48 portable.
- `30fc6a3` reduced [retained log memory](measurements/observation_storage.md) without dropping revisions. `3814303` preserves pending damage [after a drag](measurements/resize_exit.md). `f2a7690` keeps built-in model notifications stable during reentrant writes and retires expired subscriptions.
- Windows GCC Debug and Release each passed seven focused tests three times and all four installed consumers. Private desktop 110/118 in each build, with the previous seven pixel readback failures and a window stress timeout.

## Local history reads

- `11aee95` and `ff419b4` expose `ObservationHost::read_page` and `MainWindows::observation_page`. A cursor belongs to one window lifetime. The first page fixes the end of a pass while writers continue. The host keeps all revisions.
- [Six 200,000-change trials](measurements/observation_pages.md) checked every entry. A page of 1,000 records held 168,000 bytes of record storage. A full read held 33,600,000 bytes. The median longest call was 0.167 ms and 7.503 ms respectively.
- GCC Debug and Release passed the four focused tests three times, the four relocated consumers, and 105/113 on the private desktop. The same seven pixel checks and the lifecycle timeout remain. X11 and Win32 both passed the cross-thread page test 12 times.

## Windows SDK extensions

- `7a6585e` and `0c5c37e` support custom models with ordered delivery. `e4f9fad`, `385bcfa`, `4b84156` and `35be054` add Direct2D custom controls, native menus and the Gallery chart. `d30b2dc` adds package version matching. `6af9f3f` measures history retention and provides a private desktop launcher. `e8f4b4a` keeps child paints outside the synchronous show request.
- [Review and reproduction](measurements/windows_sdk.md). Both configurations passed Windows CI 111/111, Linux X11 53/53, portable 46/46 and 12 independent MSVC audit cases. Local GCC on the private desktop passed 103/111. Seven pixel checks failed and the 36-window stress test exceeded 10 seconds. It passed separately.
- Local Release package `build/ViewFerry-win64-msvc-0.1.0-f0bd737-review.zip`, 115 files. Source and package were verified on the development branch. The [retention study](measurements/observation_retention.md) measured an extra 32.1 MiB for a single 200,000-change read.

## Windows stabilization

- `ab595dd` keeps a message-only dispatcher alive through native modal loops and visible window teardown. `wait_closed()` now waits for child detachment. `8fd4c36` adds the manager popup regression. `08a5a05` routes wheel input under the pointer. `e446775` preserves static SDK libraries in shared hosts. `f66f870` aligns headers and API documentation.
- [Verification](measurements/windows_stabilization.md) covers 12/12 independent installed checks and 106/106 [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51524070117) tests in both configurations. Each isolated GCC run passed 98/106. Seven pixel checks failed and the 36-window stress test exceeded 10 seconds. The stress program passed separately. Physical pointer capture, cross-monitor DPI and frame rate still need hardware checks.
- The local Release review archive is `build/ViewFerry-win64-msvc-f66f870-review.zip`. All 111 entries matched their installed files. The unpacked Gallery and manager popup-close checks passed.

## Windows review results at `827cb13`

- The [review and capability matrix](measurements/windows_release_review.md)
  record reproduction steps, package integration, shutdown ordering, drawing
  paths and gaps. The installed Gallery and simulated manager ran on isolated
  desktops.
- MSVC 19.51 Debug and Release passed both consumers, five installed smoke
  runs and five rebuilt example tests each. Isolated CTest passed 91/99
  Release and 90/99 Debug, then 91/99 Debug on rerun. R9 Windows CI passed
  99/99 in each configuration on the same implementation.
- Separate audit probes passed 7/12 per configuration. Three SDK requests
  and manager shutdown timed out with a popup open. A fifth probe showed
  `wait_closed()` can return during a child's destruction callback. The
  audit probes are outside the registered repository suite.

## R9 acceptance

- `0bd994b` adds Linux control routing and four native Cairo/Pango painters.
  `4d6da36` makes [Task Tally](../examples/button_demo.cpp) a shared C++11
  application. `28a1d81` connects the [X11 backend](../source/main_windows/docs/linux_x11.md)
  to the same window commands, layout, observation, permission checks and
  click receipts used by Windows. No public header changed.
- `712e6f8` passed [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51516506944)
  with 99 tests, two installed consumers and five rebuilt example tests in
  each configuration. [Linux CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51516507570)
  passed 51 X11 tests, 44 portable tests, two consumers and one rebuilt example
  per configuration. [Drawing CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51516507066)
  passed on Windows, Ubuntu and macOS. The relocated packages verified all
  39 headers in C++11 and C++17 with GCC, and C++14 and C++17 with MSVC.
- WSL Ubuntu 26.04 with GCC 15.2 matched the Linux counts. Each configuration
  repeated eight window and example tests 50 times in Xvfb with `-noreset`.
  Reopening a rendered window previously hit a Cairo assertion. The backend
  now finishes the per-connection device before disconnecting XCB.
  An isolated virtual pointer clicked Task Tally at 448 × 236, then again in
  the expanded area at 560 × 270. Native captures showed 0, 1 and 2 tasks,
  followed by a clean window-manager close.
- Windows GCC 16.2 passed seven focused tests in Debug and Release. Both full
  private-desktop runs passed 91/99. Seven pixel checks and the
  `main_windows.repeated_lifecycle` timeout matched R8. On that desktop the
  real example opened, resized its button from 392 to 504, received two
  directed clicks and exited in both configurations and in the extracted
  MSVC 19.51 static-runtime build. No input desktop change was needed.
- Enable `VIEW_FERRY_X11` explicitly. Button, Label, CheckBox, ProgressBar,
  custom Control drawing and ObservationView are covered. Other built-ins
  fail attachment cleanly. The full Gallery, manager and named-pipe demos
  remain Windows-only. See the [quick start](quick_start.md) for dependencies.

## R8 acceptance

- `cb6140b` adds [VFIA v1](protocol/observation_interaction.md), filtered
  discovery and host-only grants. `05e2618` connects `MainWindows::interact`
  to the owning UI thread. A local click, an authorized controller and a
  scripted Agent reach the same `Button::on_click`. The action precedes its
  effects in the observation log. A missing, stale, disabled or unauthorized
  target never reaches the callback.
- `669716b` adds the [approval example](../examples/docs/README.md) and SDK
  checks. Run `view_ferry_interaction_demo.exe --smoke` to drop the reply
  after execution, reconnect, query the receipt, replay the call and verify
  exactly two approvals across the controller and Agent. A viewer cannot add a
  third. The visible viewer uses R7 deltas. The controller polls small filtered
  snapshots. The Windows install has 39 public headers and ten executables.
- GCC 16.2 Debug and Release each passed the 28 focused tests on a private
  Windows desktop. Repeated `main_windows.interaction`, `observation.interaction_wire`
  and `examples.interaction` with `--repeat until-fail:20` in both builds.
  Each full `ctest --preset debug` and `ctest --preset release` run passed
  90/98 on that desktop. The seven pixel checks and `main_windows.repeated_lifecycle`
  timeout match R7. No user desktop switching or physical input was used.
- Verified visible windows on the private desktop with five host controls, four
  controller controls and three viewer controls. Each source advanced the
  count once. The viewer button stayed disabled. Both close orders passed
  in Debug, Release and an extracted MSVC 19.51 static-runtime build. The host
  no longer waits for another Agent connection after sending its final state.
- [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51512349728)
  on `669716b` with MSVC 19.44 passed 98/98 in both configurations, plus 2/2
  installed consumers and 4/4 rebuilt examples per configuration.
  [Drawing CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51512349732)
  passed all six jobs. Local GCC passed the same package checks and compiled
  all headers independently in C++11 and C++17. WSL Ubuntu GCC 15.2 passed
  44/44 portable tests and 2/2 installed consumers per configuration.
- The transport is limited to trusted local Windows processes. Only an empty
  argument `click` is actionable. Each acting client has one volatile receipt
  per window. For an unconfirmed outcome, look up the receipt and reconcile
  state before deciding on another action. No cross-host networking, persistent
  deduplication or external model integration is included.

## R7 acceptance

- `88b8d06` connects [MainWindows](../source/main_windows/docs/README.md) to
  filtered publishing. Hidden fields stay private even when all controls are
  selected. Tree validation rejects cycles, wire counts are checked before
  allocation and deep subtree removal no longer leaves orphans. Consecutive
  revisions directly index the retained log.
- `d59ea51` adds [VFRO v1 and Windows pipes](protocol/observation_read_only.md).
  `1191371` adds [ObservationView](../source/observation_view/docs/README.md).
  `93b8a8c` ships the [two-process example](../examples/docs/README.md) with
  package checks. The Windows install has 28 exported targets, 37 headers
  and nine executables.
- Built with `cmake --preset debug` and `cmake --build --preset debug` and
  their release counterparts. On a private desktop, ran
  `ctest --test-dir build/debug -R "^(observation[.]|observation_view[.]|main_windows.observation|examples.read_only)"`
  for both builds. Each passed 23/23. Full `ctest --preset debug` and
  `ctest --preset release` each passed 87/95 there. The seven pixel checks
  and `main_windows.repeated_lifecycle` timeout match R6 on that desktop.
- The private desktop showed seven host children and six viewer children
  including two disabled inputs. A host resize to 638 × 424 reached the
  viewer. Fixed a false disconnect on viewer-first exit. Each close order
  passed four runs in each configuration, 16 total, without switching the
  user's input desktop.
- [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51508676773)
  at `93b8a8c` passed 95/95 with MSVC 19.44 per configuration, plus 2/2
  installed consumers and 3/3 rebuilt examples. [Drawing CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51508676663)
  passed. Local GCC 16.2 passed the relocated package checks and compiled all
  37 headers individually as C++11 and C++17. WSL Ubuntu GCC 15.2 with strict
  C++11 passed 43/43 in both builds and 2/2 consumers each. Linux exercises
  portable code and the unsupported native backend contract.
- [Five runs](measurements/r7_read_only.md) each confirmed 100 single-field
  updates. A two-digit progress value used 24 payload bytes, 52 frame bytes
  and 128 pipe bytes including the reply. Checks covered a lost update,
  snapshot recovery, reconnect, a private control change and client resizing.
  Supported native types are label, progress bar, button and checkbox.
  Other types use placeholders. This is trusted local IPC only. No network,
  remote callbacks, theme replication or custom drawing replay is implemented.
  Encoding still runs on the window thread. The host retains full history.

## R6 acceptance

- `eeef0de` fixes test portability. `02e3bb8` adds the
  [package](../toolchain/ViewFerryConfig.cmake.in), the [module export list](../source/CMakeLists.txt),
  [standalone examples](../examples/CMakeLists.txt) and both
  [quick starts](quick_start.md). `61ecf7b` adds the [consumer](../toolchain/installed_consumer/)
  and [Windows CI](../.github/workflows/package.yml).
- Followed the quick start with `cmake -S . -B build/sdk -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF`,
  `cmake --build build/sdk` and `cmake --install build/sdk --prefix "build/ViewFerry SDK"`.
  The two guides have identical code blocks. The button example built in
  strict C++11. The default Windows package includes 27 imported targets,
  26 static libraries, 34 headers, seven executables, example sources, the
  guides, LICENSE and NOTICE. The package has no release version yet.
  Use separate prefixes per configuration and toolchain. Compiler runtime
  DLLs are supplied by the toolchain.
- For GCC 16.2 Debug and Release, LLVM-MinGW 22.1.8 Release and MSVC 19.51
  Release, renamed the prefix to a path with spaces. Ran the two installed
  `--smoke` commands, rebuilt all examples from the moved sources, then ran
  both example tests. Ran the [consumer checks](CONTRIBUTING.md#checking-the-installed-package)
  with `VIEW_FERRY_CONSUMER_CHECK_HEADERS=ON`. Every header compiled on its
  own and both consumers passed under C++11/17 or MSVC C++14/17.
  A library-only GCC build also passed with custom `libs` and `public_api`
  directories. A separate `add_subdirectory` host built with no ViewFerry
  tests, examples or install rules.
- [Windows CI at 61ecf7b](https://github.com/CarolDestiny/ViewFerry/actions/runs/51505213178)
  passed 90/90 in Debug and Release with MSVC 19.44. Each also passed 2/2
  installed consumers and 2/2 rebuilt example tests.
  [Drawing CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51505213004)
  passed all six jobs. In WSL Ubuntu with GCC 15.2, both configurations passed
  41/41 plus 2/2 installed consumers. The Linux window backend reports
  unsupported creation. Three observation test fixtures privately require
  C++14 aggregate initialization. The library and headers remain C++11.
- Local desktop isolation matters. Configured and built with
  `cmake --preset debug`, `cmake --build --preset debug` and the Release
  equivalents. Ran `ctest --preset debug` and `ctest --preset release` on
  private Win32 desktops to avoid activating user windows. The ten focused
  tests passed. Full private-desktop checks passed 82/90 on R5 and R6 in
  both configurations. Seven pixel checks failed and
  `main_windows.repeated_lifecycle` timed out. One additional Release run
  timed out in `combo_box.interaction`, which passed ten consecutive retries
  and a full rerun. Use the Windows CI runner for visible-window acceptance.
  No assertions or timeouts were relaxed.

## R5 acceptance

Implementation commits are `065dbe5` for ListView, `d8ac746` for repainting
and `bd8ac08` for the manager and its tests.

- [Download manager](../examples/docs/settings_download_demo.md) keeps the
  existing `view_ferry_settings_download_demo` target. The application owns
  [scheduling](../examples/download_manager/queue.cpp), the
  [new task form](../examples/download_manager/add_dialog.cpp) and the
  [views](../examples/download_manager/manager.cpp). A single worker advances
  up to four simulated tasks. It never calls a control. The manager publishes
  changed rows and bound progress from snapshots. The activity log retains
  64 events. Tasks and model histories are in memory and can grow until exit.
- The manager, compact window and form have separate UI lifetimes. A rejected
  update during parent destruction can precede child destruction notifications.
  The application checks window state before treating it as an error. The
  [smoke test](../examples/download_manager/smoke.cpp) includes six concurrent
  close cycles, owner shutdown with a form open and progress across windows.
  The [queue test](../examples/download_manager/queue_test.cpp) covers priority,
  limits, cancellation, retries, stop and restart, and 128 concurrent submissions
  from four threads.
- [ListView](../source/list_view/docs/README.md) now supports selection
  callbacks and wheel navigation during model updates. Measuring four rows
  prevents the last stretch allocation from forcing empty space after reflow.
  When moving containers, `source/control/src/control_geometry.cpp` suppresses
  Win32 pixel copying for windows with descendants. The [pixel regression](../source/scroll_view/test/scroll_repaint.cpp)
  checks a nested footer while scrolling on an unobstructed desktop.
- Ran `cmake --preset debug`, `cmake --build --preset debug`,
  `ctest --preset debug` and the corresponding Release commands. Each preset
  passed 15 focused tests and the full 90 tests. GCC 16.2 checked all 34
  public headers independently in C++11 and C++17 with `-pedantic-errors`.
  The library and examples also built with
  `cmake --preset debug -B build/r5-std -DCMAKE_CXX_STANDARD=11 -DCMAKE_CXX_STANDARD_REQUIRED=ON -DCMAKE_CXX_EXTENSIONS=OFF -DBUILD_TESTING=OFF`
  and `cmake --build build/r5-std`. Both the manager and Gallery passed
  `--smoke` in that build.
- Manually tested new tasks, pause, failure, retry, the activity log, priority,
  themes, narrow scrolling and closing and reopening during concurrent updates.
  In Release, `view_ferry_download_queue_test.exe --cadence` averaged 16.17 ms
  over 100 queue updates using steady clock deadlines. A local relative-wait
  probe had averaged 31.45 ms. This measures simulation timing only.
  Real transfers, persistent sessions, display FPS, Linux and other toolchains
  were outside this check.

## R4 acceptance

- `source/layout` and `source/panel` handle content dimensions, bounds,
  margins, anchors, alignment, weighted rows and columns, equal-width grids
  and breakpoints. The [settings form](../examples/settings_download_demo.cpp)
  and [gallery](../examples/control_gallery_demo.cpp) use measured containers.
- `source/control` and `source/main_windows` update parent geometry before
  native resize callbacks. A pass handles same-window child requests directly
  and rejects tree mutation. Text changes coalesce layout requests. Default
  painters use [window themes](../source/control/docs/theme.md), native brushes,
  DirectWrite metrics and timer-driven hover transitions. Custom drawing
  remains separate. Native ComboBox popups keep the Windows menu appearance.
- `source/scroll_view`, `source/tab_view` and `source/toolbar` reflow nested
  content. The optional vertical scrollbar reserves up to 12 client units.
  Derived scroll views keep their own drawing path. List rows use ellipses
  and the latest simulated transfer is also shown in full above the list.
- Ran `cmake --preset debug`, `cmake --build --preset debug`,
  `ctest --preset debug` and the Release equivalents. Focused checks covered
  both demos, measured containers, hit targets, theme pixels, transitions,
  scrolling and both consumers. An early scrollbar capture test was sensitive
  to unrelated cursor movement. Dispatching each synthetic gesture in one UI
  turn passed ten consecutive Release runs.
- GCC checked 34 public headers independently with `-pedantic-errors` in both
  C++11 and C++17. The previous aggregate initialization failure is resolved.
  Configured `cmake --preset debug -B build/r4-std -DCMAKE_CXX_STANDARD=11 -DCMAKE_CXX_STANDARD_REQUIRED=ON -DCMAKE_CXX_EXTENSIONS=OFF -DBUILD_TESTING=OFF`.
  The library and demos built in strict C++11 mode. Both responsive demos
  passed their `--smoke` checks in that build.
- Manually narrowed both windows, toggled themes, ran background tasks and
  checked the slider, tabs, text wrapping and nested scrollbars. Automated
  coverage uses 96, 120, 144 and 192 DPI notifications and 14/18-unit fonts.
  This does not cover a physical monitor transition, Linux or other compilers.
  Applications still choose their DPI policy and must budget space for
  unusually large fonts in fixed-height controls.

## R3 acceptance

- `source/control`, `source/main_windows` and `toolchain` cover target recovery,
  retained dirty pixels, reentrant DPI changes and a [presentation benchmark](measurements/r3_presentation.md).
  Keep independent HWNDs. The batching experiment showed no consistent
  improvement through desktop flush. DXGI ETW was denied. Physical device
  removal, cross-monitor moves and actual scanout latency remain unverified.
- `source/model`, `source/binding` and `source/list_view` now pair snapshot data
  with revisions, drain observers on cancellation, coalesce reentrant delivery
  and keep selection by stable key. History remains unbounded in memory.
- Editable ComboBox, grouped RadioButton, Menu and TabView gained keyboard
  and pointer coverage. Traversal skips passive, disabled and hidden controls.
  Dialog waits for close callbacks and rejects self-waits. Native dialog
  content, owner input blocking and submenu presentation remain application
  responsibilities. IME composition was simulated. Live IME and clipboard
  integration were not manually tested.
- `examples/settings_download_demo.cpp` uses only public APIs. Two interactive
  runs retained distinct mirror settings. The gallery showed live list edits,
  a radio-controlled slider readout and clickable tab titles.
- Ran `cmake --preset debug`, `cmake --build --preset debug`, `ctest --preset debug`
  and their Release equivalents. Focused tests preceded the full suites.
  The recovery test passed 10 consecutive runs and the lifecycle test passed
  five. All 33 public headers passed standalone GCC syntax checks under
  `-std=c++11` and `-std=c++17` with `-pedantic-errors`. The C++11/17 consumer
  tests linked against the default toolchain build. A separate attempt to
  force the entire implementation to C++11 encountered the existing
  `LayoutValue` aggregate initialization limitation. Linux was not run.

## Earlier work

- Completed R2 rendering verification. Native controls initialize a target
  background once, clear only the dirty rectangle afterward, and draw under a
  matching D2D clip. The fallback CPU surface follows the same presentation
  clip. Same-size paints no longer call `ID2D1HwndRenderTarget::Resize()`.
- Added per-target solid-brush caching, per-control DirectWrite format caching,
  and generation-aware Image bitmap caching. A target resize, device-loss
  recovery, presentation-mode switch, or DPI notification invalidates dependent
  resources before the next frame.
- Added a native paint regression in `control.lifecycle`. It checks that an
  8x8 invalidation changes only the invalidated region and that a subsequent
  `WM_DPICHANGED` rebuilds and presents the target. The full Debug and Release
  suites remain at 79/79.
- Recorded the R2 audit in [English](measurements/r2_rendering.md) and
  [简体中文](measurements/zh/r2_rendering.md).

- Fixed interactive resize repainting on the Win32 + Direct2D backend. The
  parent paints uncovered pixels itself, child `WM_ERASEBKGND` is suppressed,
  child `WM_SIZE` invalidates the changed child, and parent resize avoids a
  full descendant invalidation. A lost D2D target still schedules another
  frame after `EndDraw()`. During the native move/size loop, child targets use
  immediate presentation to avoid serial present waits.
- Routed cross-thread control requests through the top-level window message
  path while it exists, so synchronous background updates continue through the
  Win32 move or size modal loop. Window destruction drains pending window
  requests and falls back to the thread queue for later cleanup commands.
- Added the bilingual execution plan in `docs/plans/control_library_execution.md`.
- Completed VF-03 coverage for borrowed parent-child attachment, focus changes,
  detachment after child removal, shutdown cleanup, and requests rejected during
  detachment. Added `main_windows.focus` and `main_windows.nested_close`.
- Kept the native parent-child destruction callback order as an implementation
  detail. Tests require both controls to detach and receive one destruction
  callback without requiring a specific Win32 order.
- Added the public `label` and `separator` modules with bilingual module docs,
  C++11 public-header probes, detached behavior tests, and Win32 lifecycle
  coverage. Label validates UTF-8 text and publishes `text`; Separator publishes
  horizontal or vertical `orientation`.
- Added the model-binding contract and composition-control design notes. They
  record the missing revision seam, callback lifetime requirements, borrowed
  child-management boundary, scroll state, and focus rules before those public
  APIs are implemented.
- Added the public `image` module with premultiplied BGRA8 pixel snapshots,
  Direct2D bitmap presentation, state publication, and lifecycle tests.
- Added `ValueModel::revision()` and `ItemModel::revision()` with synchronized
  implementations in the built-in mutable models. Legacy derived models keep a
  default zero revision for source compatibility.
- Added public `check_box` and `toggle_switch` modules with boolean state,
  observation publication, keyboard and mouse activation, Direct2D rendering,
  and lifecycle tests.
- Added public `radio_button`, `combo_box`, and `slider` modules. RadioButton
  keeps group exclusivity explicit, ComboBox preserves `NO_SELECTION` while
  loading items and supports editable UTF-8 text, and Slider clamps integer
  values with step and orientation support.
- Added the backend-independent `binding` module. It applies initial and newer
  model revisions serially, waits for active callbacks during unbind, blocks
  stale generations, and exposes target failures through `last_error()`.
- Added the borrowed child-management seam. Controls can query their parent and
  direct child count, while derived composites can attach and detach borrowed
  children through the owning MainWindows UI thread.
- Added public `panel` and `scroll_view` modules. Panel stores pending borrowed
  children and applies LayoutConstraints on relayout. ScrollView manages one
  borrowed content control, content and viewport sizes, clamped offsets, and
  observation state.
- Added public `tab_view` and `toolbar` modules with borrowed page/item
  management, visibility or layout handling, observation state, Direct2D
  presentation, and lifecycle tests.
- Added `examples/settings_download_demo.cpp` with a simulated download task,
  public controls, `MutableValueModel`, and `ValueBinding`. The example keeps
  worker-thread work separate from the window UI thread.
- Added public `status_bar` and `list_view` modules. StatusBar publishes text
  and bounded progress. ListView subscribes to ItemModel revisions, ignores
  stale callbacks, supports selection and keyboard navigation, and renders
  model items through Direct2D.
- Added backend-independent Menu and Dialog contracts with action-source,
  owner-window, close-race, modal, and result-lifetime rules.
- Added executable Menu and Dialog foundations. Menu validates entries, exposes
  action sources, publishes actions, and supports detached operations. Dialog
  implements modeless/modal state transitions, result retention, close
  callbacks, and join semantics without adding another native HWND.
- Added the backend-independent `model` module with editable value and item
  models, monotonic revisions, change history, and cancellable subscriptions.
- Added the public `progress_bar` module with range and value APIs, observation
  properties, Direct2D rendering, and Debug/Release lifecycle tests.
- Migrated `examples/download_demo.cpp` from its private progress control to
  `ViewFerry::ProgressBar`.
- Windows Debug and Release both passed 77/77 registered tests, including the
  C++11 and C++17 public-header probes. Linux was not run in this shell because
  its cached preset points to an inaccessible `/mnt/d/project/ViewFerry` path.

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
- Added `main_windows.creation_failure`. It registers a conflicting class with the same name, checks `WINDOW_CLASS_REGISTRATION_FAILED`, removes the conflict, and verifies a later construction and clean destruction.
- Added `set_position()`, `position()`, `set_size()`, and `size()` to the public MainWindows contract. Position uses outer-window screen coordinates. Size uses client-area pixels and converts the requested client size to a native outer size.
- Extended the lifecycle test with exact position round-tripping, client-size round-tripping, invalid zero-size rejection, unchanged outputs on failure, and `WINDOW_CLOSING` behavior.
- Added `wait_closed()` to the public MainWindows contract. It waits for the native `WM_DESTROY` notification without stopping the UI message loop and returns `SELF_JOIN` on the owning UI thread.
- Extended `main_windows.user_close` to enqueue a title update after `WM_CLOSE`, verify the update is rejected as `WINDOW_CLOSING`, then wait for the close notification and confirm the native window is gone.
- Added `main_windows.placement`. It enumerates monitor work areas, moves a top-level window to each work-area origin, and verifies the position round trip, including negative virtual-desktop coordinates when present.
- Documented that the backend preserves the active Win32 coordinate space and does not silently rescale a placement across monitors. Applications that need a physical-pixel policy must establish their process DPI policy before construction.
- Added a bilingual text editing contract to the design document. The proposed public value surface is `set_text()` and `text()`, with UTF-8 validation and no implicit application callbacks during state replay.
- Added the `text_edit` module with a public `TextEdit` control, UTF-8 validation, and synchronous `set_text()`/`text()` requests.
- Added `text_edit.text` for detached values and invalid-update preservation. Added `text_edit.lifecycle` for pre-attachment values, worker-thread updates while attached, and value preservation after detachment.
- Added the text edit module to the source tree and top-level include documentation.
- Added a Windows DirectWrite paint path. It converts the validated UTF-8 value, draws a single line inside the existing Direct2D child target, and invalidates the control after a successful value update.
- Extended `text_edit.lifecycle` to show the parent window and allow the paint path to run after the initial and worker-thread updates.
- Added `Control::on_text_input()` and `TextInputEvent` with Win32 surrogate-pair decoding from `WM_CHAR`.
- Added `TextEdit` append-at-end input and UTF-8 code-point Backspace behavior. The lifecycle test covers ASCII, BMP Unicode, a surrogate pair, and deletion of one code point.
- Added a DirectWrite text layout pass for caret placement and a focus-sensitive caret line. The lifecycle test moves focus to a second text control and back to exercise focus-loss and redraw paths.
- Added `set_selection()` and `selection()` with left-closed, right-open Unicode code-point ranges. The lifecycle test covers valid and invalid ranges, replacement by text input, and Backspace deletion.
- Added focused selection painting by mapping UTF-8 code-point boundaries to DirectWrite UTF-16 hit-test metrics. Long values remain clipped by the existing text bounds.
- Added `copy_selection()`, `cut_selection()`, and `paste()`. Cut and paste replace the logical selection, and clipboard ownership or format failures return `WINDOW_OPERATION_FAILED`.
- Added a locked-clipboard test path that covers copy, cut, and paste failure without overwriting the existing clipboard contents.
- Added `TextCompositionPhase` and `TextCompositionEvent` to the control callback contract. The Windows backend converts `GCS_RESULTSTR` and `GCS_COMPSTR` to UTF-8 and sends a result before a new preview when both are present.
- Added `TextEdit` composition state. Preview updates affect the DirectWrite presentation only, while commits replace the current code-point selection and advance the caret. Cancellation, focus loss, `set_text()`, and `set_selection()` clear uncommitted preview text.
- Extended the Windows lifecycle test with an associated IME context, empty preview updates, `WM_IME_ENDCOMPOSITION`, and focus-loss cancellation. The test confirms the committed value remains unchanged.
- Reconfigured and built both Debug and Release presets on Windows.
- Added forward Delete editing. The lifecycle test covers a caret deletion and a selected-range deletion, including restoration of the existing text state before the IME checks.
- Added left and right arrow movement. The lifecycle test covers movement in both directions, collapse of a selected range, and restoration of the text state before the IME checks.
- Added Shift state to `KeyEvent` and selection-anchor tracking to `TextEdit`. Existing non-shift movement and editing reset the anchor before subsequent selection extension.
- Added mouse press, move, release, and capture-loss handling to `TextEdit`. The lifecycle test resizes the control, drags across an ASCII value, and verifies the full code-point range.
- Added an internal horizontal offset for long values. The DirectWrite layout uses a wide single-line surface, the visible text area clips the translated drawing, and the active caret drives offset correction.
- Applied the same offset to mouse hit testing and drag updates. The lifecycle test places the caret at the end of a long value, verifies a right-edge click remains at the end, and drags outside the left edge before returning to the boundary to select the complete value.
- Added `undo()` and `redo()` to the public `TextEdit` API. History requests use the existing owner-thread queue and restore both the committed value and selection.
- Added local history snapshots for text replacement, keyboard deletion, composition commits, cut, and paste. A new value change clears the redo branch, empty history returns `INVALID_STATE`, and history allocation failure leaves the edit accepted without a corresponding entry.
- Added `KeyEvent::control` in the control contract. The Windows backend reads Control on the owning UI thread, and TextEdit maps Ctrl+Z and Ctrl+Y to the same history operations as the public methods.
- Extended `text_edit.lifecycle` to verify public undo and redo, keyboard redo, and value restoration after each operation.
- Added `text_edit.button_connection`. It derives a button with a typed `TextEdit&`, attaches both controls to one window, activates the button with Space, and verifies the callback reads the field on the owning UI thread.
- Added `view_ferry_text_edit_button_demo`, which demonstrates the same typed composition pattern in a small application.
- Added `button.shutdown_callback`. It invokes a button callback, attempts to close the active owner from that callback, verifies the request is rejected with `INVALID_STATE`, and then destructs the runtime successfully.
- Documented the active-callback shutdown boundary in the Button API pages.
- Added an observation contract to the English and Chinese design documents. It separates user actions from resulting property changes, excludes pointers and HWND values, and requires a snapshot plus consecutive revisions during subscription.
- Added the `observation` module with `ObservationHost` and `ObservationReplica`. It supports attachment and subtree removal, property changes, action records, snapshot replacement, duplicate revision suppression, and gap detection.
- Added `observation.model` and a public-header test. The model test covers tree relationships, property and action ordering, stale updates, a missing revision, and recovery through a fresh snapshot.
- Registered the module in the root source tree and README. The implementation remains independent of Win32, Direct2D, networking, and control callbacks.
- Added `Control::observation_type()` with a default `control` type and built-in `button` and `text_edit` type names.
- Added `ObservationHost::changes_since()` with retained in-memory history and invalid-future-revision checks.
- Connected `MainWindows::attach()` and `detach()` to `ObservationHost`. A successful attachment receives a stable identity for that runtime, and the binding is removed on explicit detach or top-level window destruction.
- Added `MainWindows::observation_snapshot()` and `observation_changes()` public queries. They use the existing serialized UI command path and keep result outputs unchanged on failure.
- Added `main_windows.observation_attachment`, covering empty snapshots, logical type names, add/remove revisions, reattachment with a new identity, and removal caused by `close()`.
- Updated the module, control, MainWindows and design documentation in English and Simplified Chinese. Marked the shutdown path and control-identity work as completed in the roadmap.
- Added a host property publication hook for attached controls. Position, size, visibility, and enabled updates publish `x`, `y`, `width`, `height`, `visible`, and `enabled` values.
- Initialized those six properties immediately after a successful attachment so snapshots describe the current basic control state.
- Extended `main_windows.observation_attachment` to replay initial and subsequent property changes and verify a fresh attachment still gets a new identity.
- Documented the current shareable property set and kept text values, actions, and multi-window identity allocation as separate follow-up work.
- Added an internal Backend publication helper and an attachment notification hook so built-in controls can publish control-specific state without exposing host pointers in public headers.
- Published Button labels and TextEdit committed values at attachment time and after public writes, keyboard edits, clipboard edits, IME commits, and undo or redo. Composition previews remain presentation-only.
- Added `main_windows.observation_control_values`, covering initial values, logical types, ordered revisions, and subsequent updates for both built-in controls.
- Rolled back the native attachment and observation binding when initial property publication fails, keeping a failed attach from leaving a live child behind.
- Updated the MainWindows, Button, TextEdit, and design documentation in English and Simplified Chinese.
- Added an internal action publication helper from Control Backend to MainWindows observation.
- Published `click` for completed mouse and keyboard Button activations before invoking `on_click()`.
- Added `main_windows.observation_actions`, verifying action identity, ordering, callback execution, and a callback-produced text revision.
- Updated the Button, MainWindows, and design documentation in English and Simplified Chinese.
- Added `ObservationHost::subscribe()` to copy a baseline snapshot and cursor without exposing an intermediate revision.
- Added `MainWindows::observation_subscribe()` on the owning UI command path.
- Extended the observation model and action tests to apply changes after the captured cursor and verify consecutive replica revisions.
- Documented the handoff contract and the retained-history boundary in both languages.
- Added `observation.payload_sizes`, which calculates and asserts the current logical byte counts.
- Recorded 153 bytes for a one-button baseline snapshot, 37 bytes for `text=Save now`, and 26 bytes for `click` under the temporary accounting model.
- Added bilingual measurement notes that exclude transport framing, compression, encryption, checksums, and protocol version fields.
- Defined the 28-byte little-endian frame header with magic, version, kind, flags, payload length, window identity, and revision.
- Defined UTF-8 length-prefixed payload fields, snapshot and change layouts, a 16 MiB default frame limit, and malformed-frame rejection rules.
- Kept compression, authentication, encryption, transport multiplexing, and session permissions outside the logical observation module.
- Linked the protocol note from the observation and design documentation in both languages.
- Added `<view_ferry/observation_wire.hpp>` with fixed header constants, frame kinds, and header metadata.
- Added `observation_wire_decode_header()` and `observation_wire_validate_frame()` with unchanged outputs on failure.
- Added `observation.wire` for valid frames, reserved flags, truncation, bad magic, payload limits, and revision handling.
- Kept revision zero valid for an empty initial snapshot while rejecting the root window identity.
- Added snapshot and change payload decoders with UTF-8 validation, field-boundary checks, identity checks, and output preservation on failure.
- Extended `observation.wire` with a one-control snapshot and a click action change.
- Added bounded snapshot and change encoders with UTF-8, identity, required-field, and 16 MiB payload validation.
- Extended `observation.wire` to encode then decode both a snapshot and a click action.
- Added a process-wide atomic window identity allocator to ObservationHost.
- Published the allocated identity in both `snapshot()` and `subscribe()` results.
- Extended `observation.model` to construct two hosts and verify distinct window identities.
- Updated MainWindows and design documentation to remove the default-window identity limitation.
- Added `ObservationChange::window` and populated it on every ObservationHost change.
- Added a source-window check before `ObservationReplica` accepts a change, covering stale controls with reused local identities.
- Preserved the window identity through wire change decoding and verified it during change encoding.
- Extended `observation.model` with a second host and a cross-window stale-change rejection.
- Added `main_windows.observation_replacement`, which removes one Button, attaches another, drops an action revision, recovers through a fresh snapshot, and rejects the old Button action for the new identity.
- Marked the final Stage 3 replacement and recovery acceptance item complete in both roadmap pages.
- Added `attach(Control&, Control&)` while preserving direct top-level attachment.
- Added parent identity routing and native child-window parenting on the owning UI thread.
- Rejected nested attachment when the parent is detached or belongs to another MainWindows instance.
- Rejected parent detachment while attached children remain.
- Added `main_windows.nested_controls` for attachment order, observation hierarchy, parent-detachment protection, and control reuse.
- Updated MainWindows and design documentation in English and Simplified Chinese.

- Added the `ViewFerry::layout` CMake target with the public header, implementation, tests, and bilingual module documentation.
- Added `LayoutValue`, `LayoutRect`, and `LayoutConstraints` as the public contract. Empty constraints fill the parent rectangle.
- Added `layout_pixels()`, `layout_percent()`, `layout_stretch()`, and `layout_auto()` helpers. Fixed and percentage sizes take precedence over anchors, while auto and stretch consume the available axis after margins.
- Rejected invalid percentages, negative dimensions, non-finite values, stretch anchors, margin overflow, and integer-coordinate overflow. Failed resolution leaves the output rectangle unchanged.

- Added `MainWindows::set_layout(Control&, const LayoutConstraints&)` to the public and unsupported backends.
- Added a UI-thread command that resolves root controls against the top-level client rectangle and nested controls against their native parent client rectangle.
- Reused `Backend::set_size()` and `Backend::set_position()` so layout updates preserve existing geometry properties and observation publication.
- Extended `main_windows.nested_controls` to verify fixed root layout, end-anchored nested layout, and the resulting positions and sizes.
- Stored successful layout constraints in each observation binding and added parent-aware reflow for root and nested controls.
- Added a control-host resize callback so a nested parent can reflow its children when its native client rectangle changes.
- Reused the existing geometry publication path during reflow, so `x`, `y`, `width`, and `height` changes remain observable.
- Extended `main_windows.nested_controls` to resize the top-level window and verify a percentage root layout and end-anchored child move automatically.
- Added `MainWindows::clear_layout(Control&)` to the public and unsupported backends.
- Added a UI-thread command that drops the stored constraints while preserving the current native rectangle.
- Extended `main_windows.nested_controls` to clear a percentage layout, set manual size, resize the top-level window, and verify the manual size remains.
- Added `MainWindows::relayout()` to the public and unsupported backends.
- Added a deterministic all-binding traversal for explicit reflow. Attachments are ordered parent-first because nested attachment requires an attached parent.
- Suppressed duplicate nested resize callbacks during an explicit traversal. Automatic native resize still recursively reflows descendants.
- Extended `main_windows.nested_controls` with a constrained child that becomes invalid after its parent shrinks. `relayout()` returns `INVALID_ARGUMENT` and preserves the child's previous size.
- Extended `main_windows.nested_controls` with two root siblings. After subscribing to a baseline, a top-level resize verifies the first sibling's property revision precedes the second sibling's revision.
- Added a bilingual layout contract section to the overall design document. It connects the platform-independent resolver to `set_layout()`, automatic reflow, `clear_layout()`, `relayout()`, and future snapshot reconstruction.
- Extended `main_windows.nested_controls` to alter a sibling manually, run `relayout()`, and verify the restored width is present in the observation changes after a fresh subscription.

## Verification

Environment details for this check:

- OS — Windows and Ubuntu 24.04 under WSL2
- Build presets — `debug`, `release`, `linux-debug`, and `linux-release`
- Generator — Ninja
- Result — 35 of 35 tests passed in both Windows Debug and Release presets. 18
  of 18 tests passed in both Linux Debug and Release presets.
- Commands — `cmake --build --preset debug --parallel 4`,
  `ctest --preset debug --output-on-failure`, the corresponding `release`
  commands, and under WSL `cmake --build build/linux-debug --parallel 4`,
  `ctest --test-dir build/linux-debug --output-on-failure`, with the same
  commands for `build/linux-release`. The fixture executable was also run
  directly in Windows Debug and Linux Debug and printed the documented values.

The check covers the drawing, layout, control, main window, button, observation, and C++11/C++17 toolchain tests that are currently registered. It does not prove the interactive demos, platform portability, or future remote behavior.


## Known limitations

- The first release remains a local Windows GUI library.
- The automated two-window, repeated lifecycle, user-close, close-notification, creation-failure, and placement checks exist. The interactive demo has a build check, but its manual window observations are still open.
- The stress test records process resource changes but does not yet separate one-time runtime allocation from sustained growth or set a resource budget.
- The failure path covered here is class registration failure. Native window allocation failure and thread-start failure still need separate seams or system-level tests.
- Geometry tests run against the primary Win32 backend and current monitor topology. DPI awareness selection and restoration of placement across sessions remain open.
- Window titles, basic position/size, native close notification, current virtual-desktop placement, logical text values, basic Windows text presentation, minimal keyboard editing, focused caret presentation, visual selection, horizontal scrolling, undo and redo, Windows clipboard commands, and basic IME composition are available. Candidate placement, IME attributes, DPI behavior, font metrics, history limits, and placement restoration remain open work.
- Rich layout, remote state synchronization, remote actions, and agent access remain roadmap work. Basic parent-child attachment, snapshot handoff, process-wide window identity, cross-window isolation, and replacement recovery now work in-process. The current byte counts are planning measurements rather than a wire compatibility promise.
- Observation history is retained without a size limit for the runtime lifetime. Geometry and enabled state are published for all controls, while committed text is published for the built-in Button and TextEdit controls. User actions are not yet published automatically.
- The non-Windows backend is intentionally unsupported. Its smoke test covers
  error returns and output preservation, not native window behavior.
- The current drawing tests do not compare two independent renderers. The Direct2D path presents the CPU-produced BGRA surface, so a second renderer still needs to run the shared scene before the multi-renderer roadmap item can be closed.
- The observation session is a protocol document only. No socket, handshake implementation, action channel, authentication, or capability registry has been added.
- The session decision model does not inspect an `ObservationHost` or retain
  history itself. The transport or host adapter must provide the current
  revision and earliest retained change revision accurately.
- Capability evaluation is an in-memory mapping only. It does not draw the
  unsupported placeholder or transmit a capability list.
- No compatibility claim is made for a compiler or platform that has not been tested in the current work unit.

- A stored layout policy belongs to the current attachment. Detaching and reattaching a control starts without a layout policy.
- Reflow applies size and position as two existing backend operations. A failure after the size update can leave a partial geometry update, and reflow currently reports no dedicated layout error event.
- Automatic resize-triggered failures are still not delivered to the caller. `relayout()` provides a synchronous error result for an explicit retry or validation pass.
- The current ordering contract follows attachment order. It has no independent priority or z-order policy yet.
- The design document records layout values as a future shareable field, but the observation snapshot does not publish layout constraints yet. Current observation still publishes resulting geometry properties.
- The focused test observes resulting geometry only. It does not add layout constraints to snapshots or wire frames.
- Added public-header static assertions for the new layout control methods. The existing C++11 and C++17 consumer tests cover the same include surface.
- Added `layout` to both root module summaries and added `#include <view_ferry/layout.hpp>` to both getting-started snippets.
- Added `main_windows.unsupported` for non-Windows builds. It checks the full
  public `MainWindows` operation surface, stable output arguments, the empty
  lifecycle state, and the documented unsupported error codes without creating
  native resources.
- Added `linux-debug` and `linux-release` configure, build, and test presets.
- Added non-Windows mouse-handler stubs for `TextEdit` so the portable target
  links cleanly when no native input backend is present.
- Documented the Linux or WSL verification path in the root, contributor, and
  MainWindows pages in both languages.
- Added CTest labels for the drawing reference regression, bounded visual
  consistency scene, and Win32 Direct2D native presenter.
- Added bilingual visual acceptance pages that define the current scene,
  distinguish exact CPU bytes from bounded visual comparison, and state that
  the repository has one drawing renderer today.
- Added the bilingual `docs/protocol/observation_session.md` document. It
  defines a transport-independent host/viewer handshake around `SNAPSHOT` and
  `CHANGE`, a read-only first role, reconnect selection, and unknown-control
  placeholders.
- Linked the session boundary from the design and observation module pages and
  recorded it as the first completed Stage 4 planning item.
- Added the public `observation_session.hpp` model and implementation. It
  selects `SNAPSHOT`, `CHANGES`, or `REJECTED` from a viewer hello and host
  revision state without depending on a transport.
- Added `observation.session` coverage for new viewers, retained history,
  history gaps, changed windows, protocol mismatches, unavailable windows,
  invalid revisions, and invalid host state. Failure leaves the result object
  unchanged.
- Added `observation_session_evaluate_controls()` and
  `ObservationSessionControlSupport`. It maps each snapshot control identity to
  a support flag from the viewer's known type names while leaving the original
  snapshot type and properties untouched.
- Extended `observation.session` to cover supported and unknown control types
  and to verify invalid control input leaves the support result unchanged.
- Extended the session fixture through the wire encoder. The two-control
  snapshot is 114 bytes and a one-property change is 50 bytes, including the
  28-byte frame header.
- Added `observation.session_replay`. It attaches a control, captures a
  baseline snapshot and subscription cursor, publishes two consecutive text
  changes, and applies them to a viewer replica.
- Verified that a replica which skips the first change rejects the later
  revision with `INVALID_STATE`, preserves its last valid revision, and
  recovers by applying a fresh host snapshot.
- Registered the replay fixture in the observation module CTest list. The
  focused test passed in Windows Debug and Linux Debug.
- Added `ObservationSessionAccessPolicy` and
  `observation_session_filter_snapshot()`. Sharing is disabled by default,
  an enabled empty selection shares all controls, and a selected control pulls
  in its ancestors to preserve a valid tree.
- Added `ObservationSessionClientRole` and the read-only action permission
  check. This records the future authorization decision without adding an
  action channel or executing application callbacks.
- Added `observation.session_access` coverage for disabled sharing, selected
  descendants, all-control sharing, invalid and duplicate selections, output
  preservation, and role permissions.
- Updated the observation API and protocol pages in English and Simplified
  Chinese. The policy is explicitly described as an in-memory boundary.
- Added `observation_session_filter_changes()`. It applies the same policy to
  a consecutive batch and preserves the result on failure.
- A hidden change returns `INVALID_STATE` instead of being dropped silently.
  The caller must send a fresh filtered snapshot before resuming the stream.
- Added focused coverage for one visible property change, a following hidden
  change, output preservation after rejection, and a sharing-disabled batch.
- The focused test passed in Windows Debug and Linux Debug.
- Added `observation_session_subscribe()`. It captures the host snapshot and
  cursor through the existing subscription operation, applies the visibility
  policy, and publishes both outputs only after filtering succeeds.
- Extended `observation.session_access` with a host containing a parent and a
  selected child. It verifies that the filtered subscription retains the
  ancestor and returns the host revision.
- Added `ObservationSessionActionRequest`,
  `ObservationSessionActionRejection`, and
  `observation_session_decide_action()`. The decision accepts only a visible
  controller request and never invokes an application callback.
- Extended `observation.session_access` for read-only rejection, controller
  acceptance, hidden-target rejection, and unavailable-window rejection.
- Added `observation_session_execute_action()`. It takes a fresh host snapshot,
  records an `ACTION` change only after validation succeeds, and leaves the
  host revision unchanged for rejected requests.
- Extended `observation.session_access` to verify accepted action ordering and
  no revision or output mutation for read-only and hidden-target requests.
- Added `ObservationActionHandler` and
  `observation_session_notify_action()`. The handler is notified only for an
  `ACTION` change after host recording. Invalid change kinds are rejected
  before the handler runs, and handler errors are returned without rewriting
  observation state.
- Extended `observation.session_access` with a recording handler, invalid
  change validation, and handler-error coverage.
- Added `expected_revision` to action requests and the `STALE_STATE` rejection.
  The executor compares it with a fresh host snapshot before recording an
  action.
- Extended `observation.session_access` to verify a stale request leaves the
  host revision, action output, and callback path unchanged.
- Added `ObservationSessionActionDispatchResult` and a three-argument
  `observation_session_notify_action()` overload. It reports whether the handler
  was invoked and stores the callback `ErrorCode`.
- Kept the two-argument notification API as a compatibility wrapper over the
  result-bearing overload.
- Extended `observation.session_access` to verify successful dispatch, callback
  failure, committed action preservation, and unchanged dispatch output for an
  invalid change.
- Updated the observation module and session protocol documents in English and
  Simplified Chinese. The plan now records callback outcome reporting as done.
- Focused Debug check passed `observation.session_access`.
- Windows Debug passed 30/30 registered tests.
- Windows Release passed 30/30 registered tests.
- Linux Debug passed 13/13 registered tests through WSL using the existing
  `/mnt/d/project/ViewFerry` build path.
- Linux Release passed 13/13 registered tests through WSL using the existing
  `/mnt/d/project/ViewFerry` build path.
- Invalid change kind remains rejected before the handler, while a handler
  returning `INVALID_STATE` reports that error with `invoked == true` and leaves
  the committed `ObservationChange` unchanged.
- Added a repeated notification assertion to `observation.session_access`.
  The same committed change invokes the handler again and reports a fresh
  dispatch result.
- Documented caller-side deduplication by observation window and revision in
  the module and session protocol documents in both languages.
- Marked the already implemented sharing opt-in and visible-control policy as
  complete in the roadmap.
- Windows Debug passed 30/30 registered tests after the change.
- Windows Release passed 30/30 registered tests after the change.
- Linux Debug passed 13/13 registered tests after the change.
- Linux Release passed 13/13 registered tests after the change.
- Added an ordering assertion to `observation.session_access`. It records an
  `ACTION`, changes the host before notification, and verifies the original
  action revision and value are delivered without another host snapshot or
  revision mutation.
- Documented the recorded-change boundary in the module and session protocol
  documents in both languages.
- Focused checks passed in Windows Debug, Windows Release, Linux Debug, and
  Linux Release.
- Windows Debug full suite passed 30/30 after the change.
- Windows Release full suite passed 30/30 after the change.
- Linux Debug full suite passed 13/13 after the change.
- Linux Release full suite passed 13/13 after the change.
- Added an internal mutex to `ObservationHost::Impl` and guarded attach,
  detach, property updates, action recording, subscriptions, history reads,
  snapshots, and revision reads.
- Added `observation.thread_safety` with four writer threads and one reader
  thread. It verifies every accepted property update receives a unique
  consecutive revision and the final snapshot and history contain all updates.
- Documented the host's per-operation thread-safety guarantee and the separate
  lifetime requirement. `ObservationReplica` remains without a cross-thread
  guarantee.
- The first reader assertion was corrected because `snapshot()` and
  `changes_since()` are separate operations and may legitimately observe
  different instants. The final test checks each result's own consistency.
- Windows Debug passed 31/31 registered tests.
- Windows Release passed 31/31 registered tests.
- Linux Debug passed 14/14 registered tests.
- Linux Release passed 14/14 registered tests.
- Added `ObservationHost::record_action_if_revision()` for an atomic expected
  revision check and action append.
- Updated `observation_session_execute_action()` to use the guarded append and
  convert a concurrent revision mismatch into the structured `STALE_STATE`
  decision without changing the caller's action output.
- Added `observation.session_concurrency` with two simultaneous controller
  requests carrying the same expected revision. Exactly one commits an action,
  one receives `STALE_STATE`, and history advances once.
- Documented the atomic revision boundary in the observation and session
  protocol pages in both languages.
- Windows Debug passed 32/32 registered tests.
- Windows Release passed 32/32 registered tests.
- Linux Debug passed 15/15 registered tests.
- Linux Release passed 15/15 registered tests.
- Added an internal mutex to `ObservationReplica::Impl` and guarded
  `apply_snapshot()`, `apply_change()`, `snapshot()`, and `revision()`.
- Added `observation.replica_thread_safety` with one ordered replay writer and
  one concurrent reader. It verifies monotonic snapshots and complete final
  property state.
- Updated the module and roadmap in both languages. Concurrent replica changes
  remain required to arrive in consecutive revision order because a gap is a
  protocol error, not something the mutex can repair.
- Windows Debug passed 33/33 registered tests.
- Windows Release passed 33/33 registered tests.
- Linux Debug passed 16/16 registered tests.
- Linux Release passed 16/16 registered tests.
- Added `observation.subscription_concurrency` with one host writer and one
  subscriber. It verifies filtered parent preservation and
  `snapshot.revision == cursor` across repeated concurrent subscriptions.
- Confirmed the host subscription lock captures the source snapshot and cursor
  together before filtering. Later host changes do not rewrite that result.
- Windows Debug passed 34/34 registered tests.
- Windows Release passed 34/34 registered tests.
- Linux Debug passed 17/17 registered tests.
- Linux Release passed 17/17 registered tests.
- Added `observation.bandwidth_fixture` with one `button` control and one
  `text=Save` property. It encodes the initial snapshot, changes the property
  to `Save now`, and reads the fixed frame header to report payload size.
- The fixture records 50 payload bytes and 78 complete frame bytes for the
  minimal snapshot. The property change records 29 payload bytes and 57
  complete frame bytes. The 28-byte ViewFerry frame header is included only in
  the complete-frame column.
- Kept the older logical accounting test as a separate model-shape baseline.
  Neither test measures TCP, TLS, compression, checksums, handshakes, or other
  transport implementation overhead.
- Added bilingual measurement documentation and linked it from the observation
  module pages.
- The fixture's invalid-input paths remain covered by `observation.wire`; this
  work unit intentionally measures only valid deterministic frames.
- Windows Debug passed 35/35 registered tests.
- Windows Release passed 35/35 registered tests.
- Linux Debug passed 18/18 registered tests.
- Linux Release passed 18/18 registered tests.
- Added `ObservationTransportConnection::make_resume_hello()` from the selected
  window and highest monotonic acknowledgement.
- Extended `observation.transport` to reconnect after an acknowledged batch and
  verify that no acknowledged change is requested again.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- Linux Debug passed 19/19 registered tests.
- Linux Release passed 19/19 registered tests.
- Added `ObservationTransportMetrics` and `metrics()` for delivered frames and
  bytes, retry attempts, and rejected batches.
- Extended `observation.transport` to check counters after successful delivery,
  sink failure, and invalid batch rejection.
- Windows Debug targeted transport test passed after the metrics change.
- Windows Debug passed 36/36 registered tests in the preceding full run.
- Windows Release passed 36/36 registered tests in the preceding full run.
- Linux Debug passed 19/19 registered tests in the preceding full run.
- Linux Release passed 19/19 registered tests in the preceding full run.
- Added public batch limits for frame count and complete-frame bytes.
- `begin()` checks both limits before frame validation and copying. The
  transport test covers an oversized frame-count batch and preserves the live
  connection state after rejection.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- Linux Debug passed 19/19 registered tests.
- Linux Release passed 19/19 registered tests.
- Added `ObservationTransportSendResult` and `ObservationTransportSendStatus`.
  Sink failures report `RETRY_SAME_FRAME` with the pending count, while new or
  closed connections report `RECONNECT_REQUIRED`.
- Kept the existing `ErrorCode` and boolean completion overload for callers
  that do not need diagnostics.
- Extended `observation.transport` to assert both failure classifications.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- Linux Debug passed 19/19 registered tests.
- Linux Release passed 19/19 registered tests.
- Added `ObservationHost::snapshot_at()` by replaying the retained logical
  change log into a replica. Future revisions are rejected without changing
  the output snapshot.
- Added an access-policy overload to `ObservationTransportPublisher::prepare()`.
  Sharing-disabled sessions send an empty snapshot, while visible-control
  sessions filter changes against the historical viewer baseline.
- Hidden revisions now trigger a filtered snapshot fallback rather than a
  revision gap. The transport test covers the selected control, hidden control,
  and sharing-disabled paths.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- Linux Debug passed 19/19 registered tests.
- Linux Release passed 19/19 registered tests.
- Added `ObservationTransportConnection`, `ObservationTransportBatch`, and
  `ObservationTransportSink` as a transport-neutral frame delivery seam.
- `begin()` validates complete wire frames, decision-specific frame kinds,
  window identity, and strictly increasing revisions before copying a batch.
- `send_next()` delivers one frame at a time. Sink failures keep the current
  frame pending, while successful delivery advances `SYNCHRONIZING` to `LIVE`.
- Added `observation.transport` for snapshot delivery, empty change batches,
  retry after a sink failure, acknowledgement monotonicity, invalid batches,
  and closed-connection behavior.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- Linux Debug passed 19/19 registered tests.
- Linux Release passed 19/19 registered tests.
- Added `ObservationHost::snapshot_and_changes_since()` with output preservation
  on invalid revisions and allocation failure.
- Changed the publisher to use the paired host handoff instead of two separate
  reads, so a normal host update does not create a false retry error.
- Extended `observation.transport` with a writer thread and repeated paired
  reads. Every returned history batch ends at its snapshot revision.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- Linux Debug passed 19/19 registered tests.
- Linux Release passed 19/19 registered tests.
- Added `ObservationTransportPublisher::prepare()` to capture host state, run
  the session decision, and encode either a snapshot or retained changes.
- Change preparation reads the host snapshot again after collecting history.
  A concurrent revision or window change returns `INVALID_STATE` without
  replacing the caller's batch or decision outputs.
- Extended `observation.transport` to deliver publisher output, cover an empty
  retained-change batch, and verify structured rejection for a future cursor.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- Linux Debug passed 19/19 registered tests.
- Linux Release passed 19/19 registered tests.
- Added `docs/protocol/observation_transport.md` and its Chinese translation.
  The note defines connection states, session-decision mapping, frame ordering,
  failure behavior, host lifetime, and the separation between transport policy
  and host-authoritative revisions.
- Linked the adapter boundary from both observation module pages. No production
  transport code or socket dependency was introduced.
- Extended the fixture with eight updates from `text=State 00` through
  `text=State 07`. Every change remains 29 payload bytes and 57 complete-frame
  bytes, for totals of 232 and 456 bytes.
- Documented the repeated sequence as a byte-count regression rather than a
  throughput claim.
- Added a subscription-handoff path with a distinct window identity and a
  separate control identity. It captures the baseline cursor, applies three
  updates, retrieves the retained changes, and encodes every returned record.
- The handoff records 50 snapshot payload bytes plus 87 change payload bytes,
  for 137 payload bytes. Complete frames total 78 plus 171, or 249 bytes.
- A first targeted run caught an incorrect use of the control identity as the
  wire window identity. The fixture now uses the subscribed snapshot's window
  identity, and the cross-identity path passes.
- Added session decisions for both reconnect outcomes. A covered cursor selects
  `CHANGES` and measures 87 payload bytes and 171 complete-frame bytes. A
  cursor outside the retained boundary selects `SNAPSHOT`; the current
  `State 02` value measures 54 payload bytes and 82 complete-frame bytes.
- The reconnect comparison totals 141 payload bytes and 253 complete-frame
  bytes when the current snapshot replaces the three changes. The initial
  handoff totals remain separately recorded as 137 and 249 bytes.
- The first snapshot-size expectation was corrected after observing the longer
  `State 02` value. The final fixture and documentation agree on 54/82.
- Added boundary assertions for the exact `first_retained_revision - 1`
  cursor, the first cursor outside the retained range, unsupported protocol
  versions, and unavailable windows. Rejected decisions do not encode frames.
- Windows Debug passed 35/35 registered tests.
- Windows Release passed 35/35 registered tests.
- Linux Debug passed 18/18 registered tests.
- Linux Release passed 18/18 registered tests.
## Current work unit

W100 defines queue close linearization and producer-side close races.

## Completed in this unit

- W89 started at `2026-12-19 23:36:42` with `Get-Date`. It reset both revision
  cursors when a new empty change batch is accepted and passed its targeted
  transport test.
- W90 started at `2026-12-19 23:42:53` with `Get-Date`. It made acknowledgement
  advance only to a delivered revision and added the undelivered-revision test.
- W91 started at `2026-12-19 23:44:59` with `Get-Date`. It added
  `ObservationTransportAcknowledgeResult`, preserving the original error-code
  overload, and passed its focused tests.
- W92 started at `2026-12-19 23:53:55` with `Get-Date`. It added the invalid
  UTF-8 publisher regression and documented output preservation.
- W93 started at `2026-12-19 23:56:01` with `Get-Date`. It bounded publisher
  change batches and passed the 1,025-change regression.
- W94 started at `2026-12-19 23:59:19` with `Get-Date`. It added the batch
  summary and passed accepted and over-limit summary tests.
- W95 started at `2026-12-20 00:01:34` with `Get-Date`. It added metadata-level
  batch validation and passed accepted and over-limit validation tests.
- W96 started at `2026-12-20 00:04:31` with `Get-Date`. It added the two-frame
  complete-frame regression and passed the full Windows suites.
- W97 started at `2026-12-20 00:10:37` with `Get-Date`. It added the bounded
  queue sink and producer-consumer integration coverage.
- W98 started at `2026-12-20 00:20:21` with `Get-Date`. It added queue consumer
  statuses and output-preservation tests.
- W99 started at `2026-12-20 00:23:41` with `Get-Date`.
- Added one-producer and one-consumer queue coverage for 256 ordered one-byte
  frames under an eight-frame capacity.
- The producer retries capacity pressure, the consumer retries an empty queue,
  and the final FIFO sequence and pending-byte count are checked.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- Targeted `observation.transport` passed.
- After rebuilding both configurations, Windows Debug passed 36/36 and Windows
  Release passed 36/36 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W116 started at `2026-12-20 01:11:22` with `Get-Date`.
- Added explicit remote input policy fields. Focus and text editing actions are
  rejected by default, while local TextEdit behavior remains independent.
- Added regression coverage for `focus` and `set_text` requests with no host
  revision or callback side effect.
- Marked the focus and text-editing policy roadmap item complete in both
  language pages.
- Windows Debug passed 38/38 registered tests.
- Windows Release passed 38/38 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W114 started at `2026-12-20 01:06:09` with `Get-Date`.
- Added hidden-property filtering and forbidden-action policy fields. Filtered
  snapshots and queries omit hidden properties, hidden-property changes require
  a fresh filtered snapshot, and forbidden controller actions return
  `ACTION_NOT_ALLOWED` without recording or invoking a callback.
- Extended `observation.session_access` for hidden query, subscription, change,
  and forbidden action behavior.
- Marked the hidden-field and forbidden-action roadmap item complete in both
  language pages.
- Windows Debug passed 38/38 registered tests.
- Windows Release passed 38/38 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- Marked the limited query, action, and result roadmap item complete in both
  language pages. The current surface is one control query and one structured
  action execution result.
- W113 started at `2026-12-20 01:03:12` with `Get-Date`.
- Added the handler overload of `observation_session_execute_action()` and
  `ObservationSessionActionResult`. The result combines the decision, recorded
  change, recorded flag, callback invocation, and callback error while keeping
  committed state after a callback failure.
- Added accepted, callback-error, and read-only rejection coverage.
- Windows Debug passed 38/38 registered tests.
- Windows Release passed 38/38 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W112 started at `2026-12-20 01:01:14` with `Get-Date`.
- Added `observation_session_query_control()` with a bounded query result for
  one logical control. It returns the published type and properties, reuses
  connection state validation, and leaves the host unchanged for closed,
  missing-window, or missing-target requests.
- Added query coverage to `observation.session_access`.
- Windows Debug passed 38/38 registered tests.
- Windows Release passed 38/38 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W111 started at `2026-12-20 00:59:35` with `Get-Date`.
- Added `ObservationSessionConnectionState` to action requests and a
  `CONNECTION_CLOSED` rejection. Closed requests preserve the change output and
  leave the host revision unchanged.
- Added the disconnected-request regression to `observation.session_access`.
- Windows Debug passed 38/38 registered tests.
- Windows Release passed 38/38 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W110 started at `2026-12-20 00:58:28` with `Get-Date`.
- Recorded one Windows Debug sample for all five transport measurement labels
  in the English and Chinese measurement pages: 13 microseconds for initial
  connection, 5 for 1,000 idle calls, 4 for one-line edit, 131 for 32 progress
  updates, and 2 for reconnection. These are local samples only.
- Windows Debug passed 38/38 registered tests.
- Windows Release passed 38/38 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W109 started at `2026-12-20 00:54:45` with `Get-Date`.
- Added `observation.transport_measurements` with separate initial connection,
  idle, one-line edit, continuous progress, and reconnection timing cases. It
  reports samples without performance thresholds or network claims.
- Marked the transport measurement roadmap item complete in both language pages.
- Windows Debug passed 38/38 registered tests.
- Windows Release passed 38/38 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W108 started at `2026-12-20 00:52:02` with `Get-Date`.
- Added a detached-target action regression. After the host removes a control,
  a request using the current revision returns `TARGET_UNAVAILABLE`, preserves
  the caller's change output, and leaves the host revision unchanged.
- Windows Debug passed 37/37 registered tests.
- Windows Release passed 37/37 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W107 started at `2026-12-20 00:50:47` with `Get-Date`.
- Expanded `observation.session_concurrency` from two competing controllers to
  32 concurrent requests. Exactly one action is accepted at the host revision,
  the other 31 are rejected as stale, and the retained history contains one
  action in host order.
- Marked the target validity, availability, permission, and concurrent ordering
  roadmap item complete in both language pages.
- Windows Debug passed 37/37 registered tests.
- Windows Release passed 37/37 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W106 started at `2026-12-20 00:48:18` with `Get-Date`.
- Added `observation.transport_header_client`, a C++11 executable that includes
  only the transport header, constructs a batch and queue, and completes a
  zero-byte queue transfer.
- Windows Debug passed 37/37 registered tests.
- Windows Release passed 37/37 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W105 started at `2026-12-20 00:46:55` with `Get-Date`.
- Made the public-header probe include only
  `<view_ferry/observation_transport.hpp>`, proving the transport header is
  self-contained for its public observation, session, wire, batch, queue, and
  connection declarations.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W104 started at `2026-12-20 00:45:32` with `Get-Date`.
- Moved the queue pop status enum and result before the queue class in the public
  header, removed the elaborated forward declaration, and extended the public
  header probe to name both queue diagnostics types under C++11.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W103 started at `2026-12-20 00:44:26` with `Get-Date`.
- Added zero-byte queue coverage. A null pointer is accepted for an empty frame,
  the frame consumes one frame slot but no byte budget, and accepted empty
  frames retain FIFO order through close and drain before `CLOSED`.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W102 started at `2026-12-20 00:42:05` with `Get-Date`.
- Added a bounded-queue pressure regression. It verifies that a full queue
  returns `RETRY_SAME_FRAME`, preserves the pending connection frame, increments
  the retry counter, and resumes in order after the consumer removes the first
  frame.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W101 started at `2026-12-20 00:39:35` with `Get-Date`.
- Added a closed-sink connection regression. It verifies that an accepted frame
  remains in a closed queue, `send_next()` reports `RETRY_SAME_FRAME` without
  advancing the connection, and a replacement sink can deliver the same frame
  followed by the remaining frame.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.
- W100 started at `2026-12-20 00:36:48` with `Get-Date`.
- `ObservationTransportQueueSink::close()` now keeps frames accepted before
  close so consumers can drain them. Submissions serialized after close return
  `INVALID_STATE`.
- Added 128 synchronized producer/closer races. Each run verifies that the
  mutex order yields either one retained accepted frame or one rejected
  submission, and that the closed queue reports `CLOSED` only after draining.
- Windows Debug passed 36/36 registered tests.
- Windows Release passed 36/36 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.

 - W115 started at `2026-12-20 01:08:47` with `Get-Date`.
 - Added `ObservationSessionControlRenderKind` so capability evaluation marks
   recognized controls as `NATIVE` and unknown controls as
   `UNSUPPORTED_PLACEHOLDER` while retaining logical identity, type, and policy-
   filtered properties.
 - Marked the recognized-control and unsupported-control roadmap item complete
   in both language pages.
 - Windows Debug passed 38/38 registered tests.
 - Windows Release passed 38/38 registered tests.
 - The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
   is unavailable from this Windows shell. Their 19 tests were not executable.

- W117 started at `2026-12-20 01:12:52` with `Get-Date`.
- Added `ObservationSessionHostLifecycleState` and `HOST_CLOSED`. A closed-host
  request is rejected before host snapshot access, action recording, or callback
  dispatch.
- Added host-shutdown action coverage and marked the Stage 5 action lifecycle
  item complete in both language pages.
- Windows Debug passed 38/38 registered tests.
- Windows Release passed 38/38 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.

- W118 started at `2026-12-20 01:17:35` with `Get-Date`.
- Added the Windows-only `drawing.d2d1` test. It renders the shared rounded
  geometry and clipping scene through an independent `ID2D1DCRenderTarget`,
  checks BGRA colors, untouched transparency, edge alpha, and DirectWrite text
  metrics, and keeps HWND presentation as a separate test.
- Marked the multi-renderer visual scene roadmap item complete in both language
  pages.
- Windows Debug passed 39/39 registered tests.
- Windows Release passed 39/39 registered tests.
- The cached Linux test presets still point to `/mnt/d/project/ViewFerry`, which
  is unavailable from this Windows shell. Their 19 tests were not executable.

## Next work unit

Complete the [physical release checks](measurements/desktop_sdk.md#physical-release-checks). Record actual capture and live resize intervals across mixed-DPI displays and run the station on two physical computers. Keep the development branch untagged pending the results.

## Work unit protocol

1. Start from the branch and commit recorded above.
2. Read this page, the roadmap, and the module documents involved in the unit.
3. Change one observable behavior or one supporting artifact.
4. Run the smallest relevant checks, then run the full registered test set when the change is ready.
5. Commit focused changes and push the continuous development branch.
6. Update both language versions of this page with the result, limitations, and one next work item.
