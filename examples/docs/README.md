# Examples

**English** · [简体中文](zh/README.md)

## Task station on Windows and Linux

[Start a host, viewer, controller and Agent](remote_station.md) from an SDK
with the remote example enabled. The host filters the state. A local painter
draws each new sample and unknown types fall back to a placeholder.

## Read a field on Windows and Linux

Run `view_ferry_text_edit_button_demo` (`.exe` on Windows), type a value and activate
**Read field**. The [derived button](../text_edit_button_demo.cpp) uses
typed references to read the editor and update the result label. Activating
twice with unchanged text produces two console lines.

## Task Tally on Windows and Linux

[Task Tally](../button_demo.cpp) uses only public C++11 APIs. Click **Mark
task complete**, widen the window and activate the expanded button again.
The label counts completed tasks. Press Space or Enter with the button
focused. Closing the window ends the program. Use `--smoke` for a hidden
check of layout, authorized interaction, observation and shutdown.

```powershell
cmake --preset release
cmake --build --preset release --target view_ferry_button_demo
.\build\release\view_ferry_button_demo.exe
```

For Linux, follow the [X11 setup](../../source/main_windows/docs/linux_x11.md).
The two local named-pipe examples below require Windows. The Gallery,
download manager and reader also run on X11.

## Host, controller and Agent

```powershell
cmake --preset release
cmake --build --preset release --target view_ferry_interaction_demo
.\build\release\view_ferry_interaction_demo.exe
```

The executable starts the [host](../interaction/host.cpp), a [controller](../interaction/client.cpp)
and a [read-only viewer](../interaction/observer.cpp) in separate processes.
The example records a simulated approval in memory. No external service is
involved.

1. Click **Record approval** on the host. The count becomes 1 and the source
   reads **Local**. The controller and viewer show the same count.
2. Click **Record approval** on the controller. The host checks the displayed
   revision, records approval 2 and reports **Controller**. If the host changed
   meanwhile, review the refreshed state before trying again.
3. Click **Run Agent** on the host. A scripted child finds the button by role
   and name, invokes it and reads the changed status. The count becomes 3 and
   the source reads **Agent**. The host logs one line per callback.
4. The viewer's button stays disabled. The internal note and Agent launcher
   remain private. Close the host to end the session. Closing either child
   independently leaves local operation available.

The live viewer receives bounded change batches and an idle heartbeat. The controller
polls filtered snapshots for its small status panel. Add `--smoke` to run
without visible windows. The host drops the controller reply after execution.
The controller reconnects, checks the receipt, replays the request and checks
a stale revision and an unknown receipt. The Agent then records approval 2.
A viewer on the interaction endpoint checks the filtered state and attempts
a denied click. The total must remain 2. See the [protocol](../../docs/protocol/observation_interaction.md).

## Read-only window pair

```powershell
cmake --preset release
cmake --build --preset release --target view_ferry_read_only_demo
.\build\release\view_ferry_read_only_demo.exe
```

The [host](../read_only/host.cpp) starts the [viewer](../read_only/viewer.cpp)
from the same directory. Use **Pause transfer**, **Resume transfer** and
**Repeat when complete** on the host. Drag its edge to resize both client
areas. The viewer builds native controls, disables input and uses a placeholder
for `transfer_rate`. **Private workspace** stays on the host. Closing either
window ends the demo.

The host sends a large backlog in bounded change batches. Each offer advertises
the last revision in that batch. After the viewer acknowledges it, the host
continues toward the end of the same catch-up range. Reconnecting with a matching
confirmed cursor resumes that range. A hidden revision or a client-size change
can trigger a fresh filtered snapshot.

Add `--smoke` to run hidden windows, check recovery and print the
[pipe measurements](../../docs/measurements/r7_read_only.md). The smoke test also
queues 2,079 changes, loses the connection after the first acknowledgement,
and checks `1,024 + 1,024 + 31` change frames through the fixed endpoint. It then
checks that a snapshot filters a later private control update and a hidden
property while advancing to the current revision. The [read-only
protocol](../../docs/protocol/observation_read_only.md) uses local Windows
pipes and requires no external service.

## Download demo

`download_demo.cpp` builds `view_ferry_download_demo`. It shows a small desktop
download window with a start button, a status control, and a custom progress
bar. The transfer is intentionally simulated. A worker thread updates the
progress control while the UI thread continues to own all native windows.

Configure and build the Debug preset from the repository root.

```powershell
cmake --preset debug
cmake --build --preset debug --target view_ferry_download_demo
build\debug\view_ferry_download_demo.exe
```

The example demonstrates the intended application boundary. Application work
can run on a worker thread, while control updates are submitted through the
thread-safe public control methods.

## Simulated download manager

Run the [download manager](settings_download_demo.md) and click **Try 3 samples**
to explore concurrent transfers, pausing, retries and the activity log. Close the
manager during a transfer, then click **Open manager** in the compact window
to see the queue at its current progress.

## Control gallery

![X11 Gallery with a running task and the native chart](../../docs/media/gallery_x11.png)

On a Linux X display, run `./build/x11-release/view_ferry_control_gallery_demo`.
For an isolated input test run `ctest --preset x11-release -R examples.gallery_x11`.
It starts a private Xvfb, picks an enabled mirror, drags beyond both ends
of the speed track, starts a task repeatedly, resizes during progress
and changes the chart to bars through the context menu.

`control_gallery_demo.cpp` builds `view_ferry_control_gallery_demo`. It is the
showcase for the public controls. Type into the ComboBox or press F4 to
choose a mirror. The arrow keys skip the offline option. Edit the middle of
the file name. The [model bindings](../../source/binding/docs/README.md)
preserve the caret on each echo. Check the summary under the title.
**Allow custom mirrors** switches between free text and a list. Select
Percent or Fraction, start a simulated task and drag the slider to change
its speed. Disable **Limit speed** to run at full speed. **Reset speed**
restores the 64% limit. Use Home and End for the minimum and maximum.
The [task](../gallery_task.hpp) accepts one run at a time and can restart
after completion. The worker reads an atomic value updated by the
[form callbacks](../gallery_inputs.hpp). Switching tabs or pressing a toolbar
button also scrolls the preview.

### Edit a list while a task is running

1. Select a row and press F2 or choose **Rename**. Type the new name in **Item name**
   and press Enter or **Save**. Esc and **Cancel** discard the draft.
   **Add** selects the new row by key. **Remove** clears the selection.
   An [item binding](../../source/binding/docs/README.md) enables the menu
   commands for the current selection.
2. Start **Run background task** while an edit is open. The worker inserts
   a temporary disabled row and removes it when the task ends. These changes
   move the selected row without modifying the draft.
3. Try to save. The [editor](../gallery_list.hpp) checks the captured
   [selection](../../source/list_view/docs/README.md) revision. If the list
   changed but the selected item still has the same key and text, review
   the draft and save again. If another writer renamed or removed the
   original, choose **Save copy** to create a new row or cancel. Pressing
   Enter again cannot create a copy or overwrite that writer's change.

The [interaction test](../test/gallery_list.cpp) also covers concurrent
updates, deletion and closing with unsaved text.
The default client is 844 by 672. Drag the right edge to collapse the
control groups, containers and list editor into a single scrolling column.
Choose **Dark theme** or **Light theme** to switch the window palette.
Scroll over the nested preview or drag its vertical thumb. At the boundary,
the wheel scrolls the page. Run `ctest --preset debug -R examples.responsive_gallery`
to check both arrangements in a hidden window.

Scroll down to **Sample throughput**. Right-click the [chart](../gallery_chart.hpp)
or focus it and press Shift+F10. Choose **Bar chart** or **Line chart**,
toggle **Show grid**, or press Escape to keep the current settings. The
samples are fixed. The chart uses [D2D1Control](../../source/control/docs/d2d1_control.md)
on Windows or [CairoControl](../../source/control/docs/cairo_control.md) on X11
and the native [ContextMenu](../../source/menu/docs/context_menu.md).

```powershell
cmake --build --preset debug --target view_ferry_control_gallery_demo
build\debug\view_ferry_control_gallery_demo.exe
```
