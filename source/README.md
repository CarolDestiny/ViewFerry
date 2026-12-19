# Source modules

**English** · [简体中文](zh/README.md)

The source tree is organized as independent modules. Every implemented module
keeps its public headers under `include/view_ferry`, its implementation under
`src`, its tests under `test`, and its public documentation under `docs`.

## Current module layers

| Layer | Modules | Role |
| --- | --- | --- |
| Common | `error` | Error codes shared by every public interface |
| Rendering | `drawing` | Portable drawing operations and renderer checks |
| Geometry | `layout` | Platform-independent constraint resolution |
| Control runtime | `control` | Control lifetime, input, focus, state, and drawing callbacks |
| Top-level window | `main_windows` | UI thread, Win32 window, attachment, and observation ownership |
| Built-in controls | `button`, `text_edit` | Interactive controls built on `Control` |
| Observation | `observation` | Snapshots, changes, sessions, and transport-neutral frames |

## Next module seam

`model` is reserved for the first control-library phase. It will contain the
shared editable value and item model interfaces, revisioned changes, and
thread-safe subscription lifetime. The directory skeleton is present so the
implementation can be added without changing the source tree layout. It is not
registered with CMake until its public interface is complete.

## Dependency direction

```text
error
  ↓
drawing   layout   observation
  ↓         ↓          ↓
control  ─────────── main_windows
  ↓
button  text_edit  future controls
```

The model module will depend on `error` and remain independent of Win32,
Direct2D, and concrete controls. Controls may depend on model interfaces, but
the model must not depend on control or window implementations.

## Adding a module

Create a directory with the following shape before adding its CMake target.

```text
source/<module>/
├── include/view_ferry/<module>.hpp
├── src/
├── test/
├── docs/README.md
└── docs/zh/README.md
```

Register the module in `source/CMakeLists.txt` only when it has a usable public
interface, an independent CMake target, and a public-header test.
