# Plan ViewFerry Control Library

ViewFerry needs to grow from a small Win32 and Direct2D prototype into a
complete GUI library for modern desktop applications. The plan will define a
coherent control inventory, shared interaction rules, implementation order,
and evidence for each milestone while preserving the library's thread-safe
message boundary.

## In scope

- Define the control families required by general desktop applications.
- Keep `Control` as the common base and use inheritance for custom controls.
- Keep `MainWindows` as the top-level window owner rather than a control.
- Specify common behavior for focus, keyboard input, pointer input, enabled and
  visible state, layout, drawing, and accessibility-facing observation data.
- Order implementation by dependencies so each milestone is independently
  testable and useful.
- Keep Win32 and Direct2D as the first native backend while leaving room for
  other presenters later.
- Use a general desktop application as the first acceptance scenario, including
  settings pages, forms, a download task, status feedback, and basic navigation.

## Existing foundation

- `Control` provides geometry, visibility, enabled state, focus, invalidation,
  and input callbacks.
- `Button` provides text, pointer and keyboard activation, hover, pressed, and
  focus rendering.
- `TextEdit` provides text editing, selection, clipboard operations, undo and
  redo, and text composition input.
- `MainWindows` owns a top-level native window and its UI thread.
- `DrawingContext`, layout primitives, and observation sessions already exist
  as separate modules.
- The download demo contains a private progress bar that is not yet a library
  control.

## Proposed control families

These are proposals until the user confirms the product boundary and first
application scenarios.

### Foundation controls

- Label
- Image and icon view
- Progress bar
- Separator
- Scroll bar

### Input controls

- Check box
- Radio button
- Toggle switch
- Slider
- Spin box
- Combo box
- List box
- Date and time input

### Composition controls

The current implementation prerequisites are tracked in
[`composition_controls.md`](composition_controls.md), with a
[简体中文版本](zh/composition_controls.md).

- Panel or container
- Scroll view
- Tab view
- Split view
- Group box
- Expander
- Toolbar

### Data and application controls

The first Menu and Dialog public contracts are recorded in
[`source/menu/docs/README.md`](../../source/menu/docs/README.md) and
[`source/dialog/docs/README.md`](../../source/dialog/docs/README.md). They remain
contracts until their UI-thread implementations are added.

- List view
- Tree view
- Table or grid view
- Menu bar and context menu
- Dialog and message box
- Status bar

## First complete milestone

The first public control milestone covers a usable general desktop application
without requiring the whole data platform. The accepted baseline is:

- `Label`, `Image`, `Separator`, and `ProgressBar`
- `Panel`, `ScrollView`, `TabView`, and `Toolbar`
- `CheckBox`, `RadioButton`, `ToggleSwitch`, `Slider`, and `ComboBox`
- `ListView`, `Menu`, `ContextMenu`, `Dialog`, and `StatusBar`
- The existing `Button` and `TextEdit`

`ScrollBar`, `ListBox`, `SpinBox`, and `TreeView` can be introduced when the
corresponding composite controls need them. This keeps the first milestone
usable while allowing those controls to share the same input and layout
contracts later.

## Design walkthrough

For a settings page, `MainWindows` owns a `Panel`. The panel contains labels,
text edits, check boxes, a combo box, and a button. A `ScrollView` owns the
page when the window is smaller than the content. A download page uses the
same panel and navigation controls, then updates a `ProgressBar` and
`StatusBar` from application work running outside the UI thread.

Each control owns its local interaction state and publishes stable properties
and actions through the observation layer. Composite controls own child
controls and layout rules, while application code remains responsible for its
domain model and task lifetime.

## Proposed control boundary

Primitive controls should own their value, input state, drawing, and public
events. Composite controls should inherit from `Control`, own child controls,
and expose a focused API for their composition. For example, `ScrollView` owns
scroll bars and a content child, while `TabView` owns tab headers and the
selected page.

Application code should keep domain objects and task lifetime outside the
controls. A control can accept values or items through explicit APIs and emit
changes through callbacks and observation records.

## Model interface decision

The first control milestone includes a general model interface. The model
contract should provide a stable revision, change notifications, and a defined
thread boundary so controls can refresh without taking ownership of application
tasks.

The current proposal has two model shapes under that shared contract:

- A value model for text, numbers, booleans, ranges, and selected values.
- An item model for combo boxes, list views, menus, and later tree or table
  controls.

Both shapes can use explicit reads and writes where a control supports editing.
The observation layer can expose revisions and changes without requiring a
control to serialize an application object graph.

Editable models are part of the first milestone. A model mutation can be
submitted from any application thread, produces a monotonic revision, and
records the resulting change. A bound control receives the update on its owner
UI thread and remains safe to detach while a mutation is in flight.

Model and observation history retain every logical revision. Controls may
coalesce several pending revisions into one read of the latest state and one
repaint. This keeps high frequency updates responsive without losing the data
needed for remote synchronization or audit logs.

## Implementation plan

### Phase 1: control and model foundation

- Define child ownership, attachment, detachment, focus traversal, and input
  routing for composite controls.
- Introduce the shared model contract, revisions, notifications, value models,
  item models, editable capabilities, and thread-safe subscription lifetime.
- Add common control state properties and observation records for model-backed
  controls.
- Verify detached controls, cross-thread model mutations, coalesced repaint,
  and shutdown races.

### Phase 2: foundation controls

- Promote the download demo progress bar into the public `ProgressBar` module.
- Add `Label`, `Image`, and `Separator` with the shared drawing and layout
  contracts.
- Add visual tests for colors, text metrics, alpha, clipping, disabled state,
  and resize behavior.

### Phase 3: form input controls

- Add `CheckBox`, `RadioButton`, `ToggleSwitch`, `Slider`, and `ComboBox`.
- Define keyboard navigation, focus indication, pointer capture, value change
  callbacks, and editable model bindings.
- Build a settings page example that exercises value models and background
  mutations.

### Phase 4: composition and navigation

- Add `Panel`, `ScrollView`, `TabView`, and `Toolbar`.
- Define child layout ownership, scroll range and viewport behavior, tab
  selection, keyboard navigation, and nested observation identities.
- Verify nested controls, resize and relayout, focus transfer, and shutdown.

### Phase 5: application controls

- Add `ListView`, `Menu`, `ContextMenu`, `Dialog`, and `StatusBar`.
- Bind list and menu content to item models with revision-aware updates.
- Extend the download example into a complete task page with status, progress,
  cancellation, and an observable item history.

### Phase 6: release hardening

- Exercise the full control set in Debug and Release builds with C++11 and
  C++17 public-header probes.
- Add interaction, model, observation, rendering, layout, thread-safety, and
  lifecycle tests for every public control.
- Document the public API in English with corresponding Simplified Chinese
  pages and publish a control capability matrix.

## Acceptance criteria

- A settings and task application can be built from public controls and model
  interfaces without reaching into backend headers.
- Model mutations from worker threads update controls safely and preserve every
  logical revision for observation consumers.
- Composite controls can be nested, resized, detached, and destroyed without
  dangling child or callback references.
- Each public control has a visual, interaction, lifecycle, and public-header
  test where the platform allows it.
- Win32 and Direct2D behavior is verified first, while control contracts do not
  expose Win32 types.
- The full suite passes in Debug and Release, and the public headers compile
  under the supported C++11 and C++17 checks.

## Deferred

- Cross-platform backends beyond Win32 and Direct2D.
- Remote window synchronization and multi-machine control arbitration.
- Declarative markup or automatic generation from XAML-like descriptions.

