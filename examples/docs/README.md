# Examples

The examples are small Windows programs that exercise the public ViewFerry
interfaces.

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

## Control gallery

`control_gallery_demo.cpp` builds `view_ferry_control_gallery_demo`. It is the
visual showcase for the current public controls. Its sections use a compact
vertical layout so the entire gallery remains usable in a narrow window. The
interactive section includes text editing, click-to-cycle ComboBox selection,
checkboxes, radio buttons, a toggle switch, and continuous Slider dragging.
The task section shows a background worker updating a `ProgressBar` and
`StatusBar`. The composition and catalog sections show panels, scrolling, tabs,
a toolbar, image rendering, menus, and a model-backed ListView.

```powershell
cmake --build --preset debug --target view_ferry_control_gallery_demo
build\debug\view_ferry_control_gallery_demo.exe
```
