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
| Models | `model` | Editable value and item models with revisioned changes |
| Built-in controls | `button`, `text_edit`, `progress_bar`, `label`, `separator`, `image`, `check_box`, `toggle_switch`, `radio_button`, `combo_box`, `slider`, `panel`, `scroll_view`, `tab_view`, `toolbar`, `status_bar`, `list_view`, `menu`, `dialog` | Interactive, display, composition, model, and application controls built on `Control` |
| Observation | `observation` | Snapshots, changes, sessions, and transport-neutral frames |

## Model seam

`model` contains the shared editable value and item model interfaces, revisioned
changes, and thread-safe subscription lifetime. It remains independent from
Win32, Direct2D, and concrete controls.

## Dependency direction

```text
error
  ├── drawing
  ├── layout
  ├── observation
  ├── model
  └── control
        ↓
      button  text_edit  progress_bar  label  separator  image  check_box  toggle_switch  radio_button  combo_box  slider  panel  scroll_view  tab_view  toolbar  status_bar  list_view  menu  dialog  future controls

main_windows depends on error, control, layout, and observation.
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
