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
visual showcase for the current public controls. The gallery separates live
interaction from the control catalog, so the controls that accept input are
clear. The live area includes text editing, click-to-cycle ComboBox selection,
checkboxes, radio buttons, a toggle switch, continuous Slider dragging, and a
background task. The catalog area shows panels, scrolling, tabs, a toolbar,
image rendering, menus, and a model-backed ListView. The background task also
updates a `ProgressBar` and `StatusBar` from a worker thread so the interaction
path can be tested while moving the window.

```powershell
cmake --build --preset debug --target view_ferry_control_gallery_demo
build\debug\view_ferry_control_gallery_demo.exe
```
