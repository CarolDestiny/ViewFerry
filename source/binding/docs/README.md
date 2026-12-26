# Value and item bindings

**English** · [简体中文](zh/README.md)

[Binding API](../include/view_ferry/binding.hpp) · [Control adapters](../include/view_ferry/control_binding.hpp) · `ViewFerry::binding`

Use `ValueBinding` for one-way delivery from a `ValueModel` to a borrowed
`ValueBindingTarget`. Include the adapter header and link the chosen control
module. Read input fields explicitly to commit a settings form.

| Adapter | Model kind | Control method |
|---|---|---|
| `TextBindingTarget<T>` | `TEXT` | `set_text` |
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
connects one application model to both a ListView and a Menu.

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
