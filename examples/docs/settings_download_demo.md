# Simulated download manager

**English** · [简体中文](zh/settings_download_demo.md)

Build and run the Windows application from the repository root.

```powershell
cmake --preset release
cmake --build --preset release --target view_ferry_settings_download_demo
build\release\view_ferry_settings_download_demo.exe
```

The example uses public ViewFerry headers. It keeps tasks in memory, opens no
network connections and writes no downloaded files. The separate
[control gallery](README.md#control-gallery) demonstrates individual controls.

## Try the queue

1. Click **Try 3 samples**. At the initial limit of two, two tasks run and one
   waits. Select the first row and click **Pause**. The waiting task takes its
   slot. **Resume** returns a paused task to the queue at its saved progress.
2. The second sample fails at 40% on its first attempt. Select that row and
   click **Retry from start**. The task keeps its number and starts attempt
   two at zero. **Cancel task** is final. **Activity** shows the newest 64
   events, most recent first.
3. Click **+ New task** to open a modeless form. Enter a destination and choose
   or type a mirror. Set priority and optionally simulate one failure or retry
   automatically once. Blank destinations and mirrors are rejected. Use
   **Add to queue** or press Enter in either editable field.
4. In **Settings**, choose one to four concurrent tasks, drag the priority
   slider, toggle automatic retry or choose a theme. Click **Apply settings**.
   Priority and retry defaults apply to newly opened forms. The three samples
   always use their preset values. A form already open retains its settings.
5. Narrow the window to put the details below the list. Scroll the list with
   the wheel or select rows with Up, Down, Home and End. At the first or last
   row, further wheel movement in that direction scrolls the page.

Higher numbers have priority, from 1 to 5. Equal priorities use creation order.
New tasks wait for a free slot. Reducing the limit returns lower-priority
running tasks to the queue first, preserving partial progress.

## Add a task from the keyboard

1. Press Enter on **+ New task**. The destination starts selected. Type to
   replace it, or press Enter to keep it and submit the defaults.
2. Tab moves through Destination, Mirror, Priority, the two checkboxes,
   Cancel and Add to queue, then back to Destination. Shift+Tab reverses the
   order. Space toggles a checkbox. Enter on Priority opens its list.
3. Press F4 on Mirror or Priority. Enter accepts a highlighted item and Esc
   dismisses the menu. During text composition the input method handles
   Enter and Esc. Use another key press after composition or the menu ends.
4. Enter in Destination or Mirror validates the fields. Focus moves to the
   first blank field. A successful submission queues one task, even if you
   hold Enter. Esc outside composition and menus cancels the form. On the
   Queue page focus returns to **+ New task**. Cancelling from a different
   manager page leaves that page in place.

## Window lifetime

| Action | Result |
| --- | --- |
| Close the manager with running, queued or paused tasks | Destroy the manager and switch to a compact window. Active downloads continue. |
| Choose **Compact view** | Show the compact window even if the queue is idle. The bar averages progress across all tasks except cancelled tasks. |
| Choose **Open manager** | Rebuild the controls, bind fresh models to the current tasks and restore the selection and applied settings. |
| Close the manager with no pending work, click **Quit** or close the compact window | Stop and join the worker and discard this session. |

Leaving the manager also closes any unsubmitted form. The compact window stays
available after the final task completes so you can review the results.

## Implementation and checks

The [application](../settings_download_demo.cpp) owns the [queue](../download_manager/queue.cpp)
across window lifetimes. One worker advances the running simulations together.
It signals revisions without touching the UI. The [manager](../download_manager/manager.cpp)
takes snapshots, updates keyed list rows on state or whole percentage changes,
and uses [value bindings](../../source/binding/docs/README.md) for status and
progress. The [dialog](../download_manager/add_dialog.cpp) uses a separate
`MainWindows` for the public controls. Window callbacks never join the worker.

```powershell
cmake --build --preset release --target view_ferry_download_queue_test
ctest --preset release -R 'examples\.(download_queue|settings_download)'
build\release\view_ferry_download_queue_test.exe --cadence
```

The queue test covers scheduling, concurrent submission and retries. The
manager's `--smoke` check uses hidden windows and an accelerated simulation
to exercise the form, menu, settings, reflow, close races and rebinding.
`--cadence` measures 100 worker updates at a requested 16 ms interval.
It does not measure presentation or monitor refresh.

`--smoke-keyboard` sends keys directly to this process's own windows. It checks
the focus cycle in both directions, validation, a Unicode destination, queue
contents, repeated submission, cancellation and the next form's defaults.

`--smoke-popup-close` shows the manager and its new-task form, posts F4 to
Mirror and verifies that its native menu is open before closing the main window.
The test requires the form and process to exit within the 30-second CTest limit.
