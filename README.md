# ViewFerry

**English** · [简体中文](docs/zh/README.md)

**A C++11 GUI library for applications that own their main thread.** Each
top-level window runs its own UI thread. Create a window in a worker, call
its controls from application threads and close it while the rest of your
program keeps running.

[Start with a button](docs/quick_start.md) · [Explore 18 controls](docs/controls.md) · [Run the task station](examples/docs/remote_station.md) · [SDK verification](docs/measurements/desktop_sdk.md) · [Development status](docs/work_state.md)

![The task station, a read-only viewer and an authorized controller](docs/media/task_station.png)

The three windows above use the same task state. Only the host runs the
application callback. The optional [remote example](examples/docs/remote_station.md)
uses mutually authenticated TLS. The host publishes filtered fields, including
one new chart sample per action. The viewer redraws locally and an Agent can
query the same state and request permitted clicks. Local applications need
neither OpenSSL nor a listener.

**Windows** uses Win32 child windows, Direct2D and DirectWrite. Try the
[Gallery](examples/docs/README.md#control-gallery), [simulated download
manager](examples/docs/settings_download_demo.md) and [display check](toolchain/display_check/README.md).
Use the [constraint layout](source/layout/docs/README.md), [editable models](source/model/docs/README.md)
and [bindings](source/binding/docs/README.md) independently.

**SDK 0.1.0 (development)** — Use [custom models](source/model/docs/README.md#subscriptions-for-custom-models)
with your own storage. In the [Gallery](examples/docs/README.md#control-gallery),
right-click the sample chart to try [ContextMenu](source/menu/docs/context_menu.md)
and [native Direct2D drawing](source/control/docs/d2d1_control.md).

**Linux X11** runs the same [Gallery](examples/docs/README.md#control-gallery)
and [simulated download manager](examples/docs/settings_download_demo.md).
The [X11 backend](source/main_windows/docs/linux_x11.md) draws all 18 controls
with Cairo and Pango. Use [CairoControl](source/control/docs/cairo_control.md)
for direct custom drawing. The Windows named-pipe examples remain platform-specific.

| [Gallery](examples/control_gallery_demo.cpp) | [Download manager](examples/settings_download_demo.cpp) |
| --- | --- |
| ![Dark Gallery with an active task and the Cairo bar chart](docs/media/gallery_x11.png) | ![Three simulated downloads with two active and one queued](docs/media/downloads_x11.png) |

[Vision](docs/vision.md) · [Contributing](docs/CONTRIBUTING.md) · [Coding standards](docs/coding_standards.md) · [Design](docs/design.md) · [Roadmap](docs/plan.md)

## Goals for the first release

- **Keep the main thread available.** Any application thread can create a top-level window. Each window has its own UI thread and message loop.
- **Use ordinary C++ objects.** Store windows and controls as members, derive custom controls, and call methods without switching threads yourself.
- **Control rendering and interaction.** Controls implement their own behavior and customize their appearance through a portable drawing API.
- **Close windows independently.** The caller decides when to wait for a window. Closing a window leaves application shutdown under the caller's control.

## Getting started

Follow the [quick start](docs/quick_start.md) to install ViewFerry. Run the Gallery on Windows or Linux X11 and compile a clickable button. An application with an existing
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

The [source tree](source/) groups code by feature. Its [module index](source/README.md) records the dependency direction. [error](source/error/docs/README.md) defines shared errors, [drawing](source/drawing/docs/README.md) defines drawing operations and consistency requirements, [layout](source/layout/docs/README.md) defines platform-independent geometry constraints, [control](source/control/docs/README.md) defines the base control, [model](source/model/docs/README.md) defines editable value and item models, [button](source/button/docs/README.md) provides a semantic-click control, [text_edit](source/text_edit/docs/README.md) provides logical UTF-8 text values, [progress_bar](source/progress_bar/docs/README.md) provides a bounded progress display, [label](source/label/docs/README.md) provides a text display control, [separator](source/separator/docs/README.md) provides an orientation-aware divider, [observation](source/observation/docs/README.md) provides filtered state and local pipes, [remote](source/remote/docs/README.md) transfers bounded pages, [observation_view](source/observation_view/docs/README.md) reconstructs controls, and [main_windows](source/main_windows/docs/README.md) defines the top-level window API. Include them with the following paths.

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
cmake --preset x11-release
cmake --build --preset x11-release --target view_ferry_control_gallery_demo
./build/x11-release/view_ferry_control_gallery_demo
```

The [roadmap](docs/plan.md) records the accepted milestones and independent follow-up work.

The [design notes](docs/design.md) describe threading, control lifetimes, synchronization, and agent access. They also identify open decisions.

## Long-term goals

The host runs application logic. Remote clients synchronize window state and draw locally. Viewers can watch, while authorized users and agents can send action requests to the host. We aim to keep bandwidth and memory use low and publish reproducible measurements.

The current window backends are Windows and Linux X11. Later work may include more platforms and tools that generate C++ from a description language such as XAML. Handwritten C++ will remain a complete way to build the UI.

## License

ViewFerry was created by [CarolDestiny](https://github.com/CarolDestiny) and is licensed under the [Apache License 2.0](LICENSE). See [NOTICE](NOTICE) for attribution.
