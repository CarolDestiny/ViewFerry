# ViewFerry

**English** · [简体中文](docs/zh/README.md)

ViewFerry is a C++ GUI library in development for local and remote interaction. Your application keeps control of its main thread. Windows can open, run, and close independently.

Imagine a long computation already in progress. A worker thread opens a monitor and updates its progress. Closing the monitor leaves the computation running. Eventually, you should be able to open the same view on another machine or authorize an agent to inspect its state and request actions.

**Current status** — The repository contains a control base class, a deterministic integer rasterizer with exact golden-pixel tests, and Win32 child-window presentation. The renderer is platform-independent; cross-platform CI coverage is being established. The features below describe the design goals.

[Vision](docs/vision.md) · [Contributing](docs/CONTRIBUTING.md) · [Coding standards](docs/coding_standards.md) · [Design](docs/design.md) · [Roadmap](docs/plan.md)

## Goals for the first release

- **Keep the main thread available.** Any application thread can create a top-level window. Each window has its own UI thread and message loop.
- **Use ordinary C++ objects.** Store windows and controls as members, derive custom controls, and call methods without switching threads yourself.
- **Control rendering and interaction.** The first backend uses Win32 child windows for input. Controls implement their own behavior and draw through the shared deterministic pixel API; platform code only presents the resulting buffer.
- **Close windows independently.** The caller decides when to wait for a window. Closing a window leaves application shutdown under the caller's control.

## Getting started

The [source tree](source/) groups code by feature. [error](source/error/docs/README.md) defines the shared error codes, [drawing](source/drawing/docs/README.md) defines deterministic platform-independent rasterization, [control](source/control/docs/README.md) defines the shared base class, and [main_windows](source/main_windows/docs/README.md) declares the public interface for top-level windows. Include them with the following paths.

```cpp
#include <view_ferry/control.hpp>
#include <view_ferry/error.hpp>
#include <view_ferry/main_windows.hpp>
```

See the [contributor guide](docs/CONTRIBUTING.md) to integrate ViewFerry into an existing project or add a module. To run the [toolchain checks](toolchain/) on Windows, run these commands from the repository root.

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

The first [roadmap milestone](docs/plan.md) is a demo in which a worker opens two windows. Both should stay responsive and close independently while the original program continues to run.

The [design notes](docs/design.md) describe threading, control lifetimes, synchronization, and agent access. They also identify open decisions.

## Long-term goals

The host runs application logic. Remote clients synchronize window state and draw locally. Viewers can watch, while authorized users and agents can send action requests to the host. We aim to keep bandwidth and memory use low and publish reproducible measurements.

Windows comes first. Later work may include other platforms and tools that generate C++ from a description language such as XAML. Handwritten C++ will remain a complete way to build the UI.

## License

ViewFerry was created by [CarolDestiny](https://github.com/CarolDestiny) and is licensed under the [Apache License 2.0](LICENSE). See [NOTICE](NOTICE) for attribution.
