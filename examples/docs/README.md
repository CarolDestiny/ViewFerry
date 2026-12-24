# Examples

**English** · [简体中文](zh/README.md)

The examples are small Windows programs that exercise the public ViewFerry
interfaces.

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

Add `--smoke` to run hidden windows, check recovery and print the
[pipe measurements](../../docs/measurements/r7_read_only.md). The [read-only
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

`control_gallery_demo.cpp` builds `view_ferry_control_gallery_demo`. It is the
showcase for the public controls. Type into the ComboBox or press F4 to
choose a mirror. Select Percent or Fraction, drag the slider and click
**Read slider value**. Run a simulated background task, switch tabs, or use
the toolbar to change both the tab and scroll position. Add, rename and remove
items with the menu next to the list. Each action updates the model revision.
The default client is 844 by 672. Drag the right edge to collapse the two
control groups and the three container columns into a single scrolling page.
Choose **Dark theme** or **Light theme** to switch the window palette.
Scroll over the nested preview or drag its vertical thumb. At the boundary,
the wheel scrolls the page. Run `ctest --preset debug -R examples.responsive_gallery`
to check both arrangements in a hidden window.

```powershell
cmake --build --preset debug --target view_ferry_control_gallery_demo
build\debug\view_ferry_control_gallery_demo.exe
```
