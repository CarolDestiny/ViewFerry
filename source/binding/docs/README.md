# Value and item bindings

**English** · [简体中文](zh/README.md)

[Binding API](../include/view_ferry/binding.hpp) · [Control adapters](../include/view_ferry/control_binding.hpp) · `ViewFerry::binding`

Use `ValueBinding` for one-way delivery from a `ValueModel` to a borrowed
`ValueBindingTarget`. Include the adapter header and link the chosen control
module. Applications can commit a complete form on demand or write each
user edit back from a control callback.

| Adapter | Model kind | Control method |
|---|---|---|
| `TextBindingTarget<T>` | `TEXT` | `set_text` |
| `TextEditBindingTarget` | `TEXT` | `set_text_if_changed` |
| `CheckedBindingTarget<T>` | `BOOLEAN` | `set_checked` |
| `IntegerBindingTarget<T>` | `INTEGER` | `set_value` with an integer parameter |

The adapter rejects mismatched kinds and narrowing overflow with
`INVALID_ARGUMENT`. The control enforces its own range and editability rules.

## Example

```cpp
#include <view_ferry/control_binding.hpp>
#include <view_ferry/progress_bar.hpp>
#include <view_ferry/value_model.hpp>

view_ferry::ErrorCode example() noexcept {
    using namespace view_ferry;
    ModelValue amount;
    amount.kind = ModelValueKind::INTEGER;
    amount.integer_value = 25;
    MutableValueModel model(amount);
    ProgressBar bar;
    IntegerBindingTarget<ProgressBar> target(bar);
    ValueBinding link;
    return link.bind(model, target);
}
```

## Text editing and keyed choices

Use [TextEditBindingTarget](../include/view_ferry/text_edit_binding.hpp)
with `ViewFerry::text_edit` for an editor that writes to its own model.
In `on_text_edited`, copy the committed string into a `TEXT` value, call
`model.write` and handle the returned status. When the model echoes that
string, the adapter leaves the selection and composition intact. A changed
value replaces the text and moves the caret to the end. Model delivery never
calls the user edit hook. The [Gallery form](../../../examples/gallery_inputs.hpp)
demonstrates explicit writeback. A failed write leaves the local edit intact.
The application decides whether to keep or revert it.

[ComboBoxBindingTarget](../include/view_ferry/combo_box_binding.hpp) uses
`ItemBinding` and `ViewFerry::combo_box`. Each snapshot replaces the choices
with [`set_options`](../../combo_box/docs/README.md). A selected key follows
insertions, moves and label changes. Removing or disabling that option clears
the selection. This binding updates the available options. For a user choice,
read `selected_item` in `on_selection_edited` and store the key in your
application. A displayed label or an index may refer to a different row after
a later update.

## Menu commands from an item model

Link `ViewFerry::binding` and `ViewFerry::menu`. Keep the borrowed objects
alive for the entire binding. Declare the link last so that it is the first
object destroyed.

```cpp
#include <view_ferry/menu_binding.hpp>

using namespace view_ferry;
MutableItemModel commands;
Menu menu;
MenuBindingTarget target(menu);
ItemBinding link;
// During setup, insert the initial commands or bind an empty model.
auto status = link.bind(commands, target);
```

[ItemBinding](../include/view_ferry/item_binding.hpp) delivers a complete
ordered snapshot with its revision to `ItemBindingTarget::apply_items`.
The target can read the vector during the call. Copy data that must outlive
the callback. [MenuBindingTarget](../include/view_ferry/menu_binding.hpp)
turns each row into an unchecked command. It uses `key` as the action ID
and copies `text` and `enabled`. Use nonempty unique UTF-8 keys without
embedded NUL bytes. Replacing the list cancels a pending click or key press.
Use `Menu::set_items` directly for separators, checked entries or submenus.

An invalid command list leaves the last valid menu visible. An initial
failure releases the subscription. After setup a failed update keeps the
link active so a later valid snapshot can recover. Model writes report
their own result. Check `last_error()` on the link for delivery failures.
The [installed consumer](../../../toolchain/installed_consumer/custom_model.cpp)
connects one application model to a ListView, a Menu and a ComboBox.

## Stopping updates from a window callback

A worker calling a control setter can be waiting for the window thread.
If that window waits in `unbind()` at the same time, neither thread can
finish. `ValueBinding` and `ItemBinding` provide the same two steps.

1. Call `request_unbind()` from the window callback and let it return.
   The binding stops accepting notifications, drops pending refreshes and
   reports `active() == false`. The call does not wait for delivery. A target
   callback already dispatched may finish later, even after the request
   returns. Its result no longer changes `applied_revision()` or `last_error()`.
2. Call `unbind()` on the application thread, or let the binding go out of
   scope there. This releases the subscription and waits for delivery to
   finish. Keep the model, target and control alive until then. A binding
   with a stop request pending rejects a new `bind()` with `INVALID_STATE`.

Repeated requests and requests on an idle binding succeed. A request during
initial delivery makes `bind()` fail and release the subscription. This
[regression test](../test/request_unbind.cpp) exercises both binding types.

## Delivery and lifetime

- `bind(model, target)` subscribes before reading the initial snapshot. It
  applies that snapshot synchronously. Failure releases the subscription.
  A second bind during active delivery or cancellation of the link during
  initial delivery makes `bind` return `INVALID_STATE`.
- A writer can deliver updates on its own thread. Control methods route
  attached changes to the UI thread. Concurrent or reentrant writes can
  share a later delivery. The [model](../../model/docs/README.md) keeps
  ordered change metadata even when display updates coalesce.
- For both bindings `applied_revision()` reports the last successfully
  delivered snapshot revision. It starts at zero on each bind and retains
  the last result after unbinding. A revision-zero model also reports zero.
- `active()` reports whether the binding accepts changes. `last_error()`
  returns the latest read or delivery error. Successful delivery clears it.
- `unbind()` and destruction wait for in-flight delivery. Call from the
  application thread when a worker may be waiting for the window thread.
  A target may unbind itself but must finish its current callback before
  rebinding or destroying the binding, target or model. Keep the control alive
  until delivery ends. A detached, live control can receive updates and later
  attach to another window.
