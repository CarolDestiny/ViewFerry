# Value binding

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

## Delivery and lifetime

- `bind(model, target)` subscribes before reading the initial snapshot. It
  applies that snapshot synchronously. Failure releases the subscription.
  A second bind during an active delivery returns `INVALID_STATE`.
- A writer can deliver updates on its own thread. Control methods route
  attached changes to the UI thread. Concurrent or reentrant writes can
  share a later delivery. The [model](../../model/docs/README.md) keeps
  ordered change metadata even when display updates coalesce.
- `active()` reports whether the binding accepts changes. `last_error()`
  returns the latest read or delivery error. Successful delivery clears it.
- `unbind()` and destruction wait for in-flight delivery. Call from the
  application thread when a worker may be waiting for the window thread.
  A target may unbind itself but must finish its current callback before
  rebinding or destroying the binding, target or model. Keep the control alive
  until delivery ends. A detached, live control can receive updates and later
  attach to another window.
