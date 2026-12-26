# ViewFerry

**English** · [简体中文](docs/zh/README.md)

ViewFerry is a C++ GUI library in development for local and remote interaction. Your application keeps control of its main thread. Windows can open, run, and close independently.

Imagine a long computation already in progress. A worker thread opens a monitor and updates its progress. Closing the monitor leaves the computation running. Eventually, you should be able to open the same view on another machine while keeping application logic on the host.

**Current status** — ViewFerry supports top-level and custom child windows on Win32, a Direct2D presenter, layout constraints, [read-only synchronization across two local processes](docs/protocol/observation_read_only.md), an editable model module, revision-aware value binding, public Label, Separator, Image, CheckBox, ToggleSwitch, RadioButton, ComboBox, Slider, Panel, ScrollView, TabView, Toolbar, StatusBar, ListView, Menu, Dialog, and ProgressBar controls, and a [simulated download manager](examples/docs/settings_download_demo.md) that keeps its queue alive across windows. The [execution plan](docs/plans/control_library_execution.md) tracks distribution, read-only synchronization and [host-authorized interaction](docs/protocol/observation_interaction.md).

**Windows SDK 0.1.0 (development)** — Use [custom models](source/model/docs/README.md#subscriptions-for-custom-models)
with your own storage. In the [Gallery](examples/docs/README.md#control-gallery),
right-click the sample chart to try [ContextMenu](source/menu/docs/context_menu.md)
and [native Direct2D drawing](source/control/docs/d2d1_control.md).

**Linux X11** — The [second backend](source/main_windows/docs/linux_x11.md)
runs the same [Task Tally](examples/button_demo.cpp) as Windows. It supports
Button, Label, CheckBox, ProgressBar, custom Control drawing and the read-only
view. The full Gallery and download manager still run on Windows.

[Vision](docs/vision.md) · [Contributing](docs/CONTRIBUTING.md) · [Coding standards](docs/coding_standards.md) · [Design](docs/design.md) · [Roadmap](docs/plan.md)

## Goals for the first release

- **Keep the main thread available.** Any application thread can create a top-level window. Each window has its own UI thread and message loop.
- **Use ordinary C++ objects.** Store windows and controls as members, derive custom controls, and call methods without switching threads yourself.
- **Control rendering and interaction.** Controls implement their own behavior and customize their appearance through a portable drawing API.
- **Close windows independently.** The caller decides when to wait for a window. Closing a window leaves application shutdown under the caller's control.

## Getting started

Follow the [quick start](docs/quick_start.md) to install ViewFerry. On Windows, run
the Gallery and compile a clickable button. An application with an existing
`app` target can link just the modules it uses.

```cmake
find_package(ViewFerry CONFIG REQUIRED)
target_link_libraries(app PRIVATE ViewFerry::main_windows ViewFerry::button)
```

To see synchronization, run `view_ferry_read_only_demo.exe` with its sibling
`view_ferry_read_only_viewer.exe` installed. The host runs a simulated transfer.
The second process rebuilds shared controls, displays an unsupported type as a
placeholder and omits a private label. [Measure the traffic](docs/measurements/r7_read_only.md)
with `--smoke`.

Run `view_ferry_interaction_demo.exe` to try [host-authorized clicks](examples/docs/README.md).
Record an approval locally, then on the controller. Use **Run Agent** on
the host for a third click. All three use the same callback. A separate
viewer displays the result and keeps input disabled.

## Source modules

The [source tree](source/) groups code by feature. Its [module index](source/README.md) records the dependency direction. [error](source/error/docs/README.md) defines shared errors, [drawing](source/drawing/docs/README.md) defines drawing operations and consistency requirements, [layout](source/layout/docs/README.md) defines platform-independent geometry constraints, [control](source/control/docs/README.md) defines the base control, [model](source/model/docs/README.md) defines editable value and item models, [button](source/button/docs/README.md) provides a semantic-click control, [text_edit](source/text_edit/docs/README.md) provides logical UTF-8 text values, [progress_bar](source/progress_bar/docs/README.md) provides a bounded progress display, [label](source/label/docs/README.md) provides a text display control, [separator](source/separator/docs/README.md) provides an orientation-aware divider, [observation](source/observation/docs/README.md) provides filtered state and local pipes, [observation_view](source/observation_view/docs/README.md) reconstructs controls, and [main_windows](source/main_windows/docs/README.md) defines the top-level window API. Include them with the following paths.

```cpp
#include <view_ferry/button.hpp>
#include <view_ferry/binding.hpp>
#include <view_ferry/control_binding.hpp>
#include <view_ferry/control.hpp>
#include <view_ferry/drawing.hpp>
#include <view_ferry/error.hpp>
#include <view_ferry/layout.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/image.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/model.hpp>
#include <view_ferry/progress_bar.hpp>
#include <view_ferry/separator.hpp>
#include <view_ferry/check_box.hpp>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/text_edit.hpp>
#include <view_ferry/toggle_switch.hpp>
#include <view_ferry/radio_button.hpp>
#include <view_ferry/slider.hpp>
#include <view_ferry/panel.hpp>
#include <view_ferry/scroll_view.hpp>
#include <view_ferry/tab_view.hpp>
#include <view_ferry/toolbar.hpp>
#include <view_ferry/status_bar.hpp>
#include <view_ferry/list_view.hpp>
#include <view_ferry/menu.hpp>
#include <view_ferry/dialog.hpp>
```

See the [contributor guide](docs/CONTRIBUTING.md) to integrate ViewFerry into an existing project or add a module. The [examples](examples/docs/README.md) include the simulated download window and the control gallery. To run the [toolchain checks](toolchain/) on Windows, run these commands from the repository root.

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

The default portable build can be checked from a Linux or WSL shell with the
`linux-debug` or `linux-release` presets. Run them from the repository root.

```bash
cmake --preset linux-debug
cmake --build --preset linux-debug
ctest --preset linux-debug
```

These presets test the portable modules and the no-backend error contract.
To open windows, [install the X11 dependencies](source/main_windows/docs/linux_x11.md)
and use a separate build directory.

```bash
cmake -S . -B build/x11 -G Ninja -DVIEW_FERRY_X11=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/x11 --target view_ferry_button_demo
./build/x11/view_ferry_button_demo
```

The [roadmap](docs/plan.md) records the accepted milestones and independent follow-up work.

The [design notes](docs/design.md) describe threading, control lifetimes, synchronization, and agent access. They also identify open decisions.

## Long-term goals

The host runs application logic. Remote clients synchronize window state and draw locally. Viewers can watch, while authorized users and agents can send action requests to the host. We aim to keep bandwidth and memory use low and publish reproducible measurements.

Windows comes first. Later work may include other platforms and tools that generate C++ from a description language such as XAML. Handwritten C++ will remain a complete way to build the UI.

## License

ViewFerry was created by [CarolDestiny](https://github.com/CarolDestiny) and is licensed under the [Apache License 2.0](LICENSE). See [NOTICE](NOTICE) for attribution.
