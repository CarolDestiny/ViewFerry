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
visual showcase for the current public controls. The gallery groups inputs,
feedback controls, composition controls, model-backed navigation, a toolbar,
tabs, a scroll view, an image, and the agent-action path in one window. The
background task also updates a `ProgressBar` and `StatusBar` from a worker
thread so the interaction path can be tested while moving the window.

```powershell
cmake --build --preset debug --target view_ferry_control_gallery_demo
build\debug\view_ferry_control_gallery_demo.exe
```
