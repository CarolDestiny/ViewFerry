# Value binding

`ViewFerry::ValueBinding` connects a `ValueModel` to a backend-independent
`ValueBindingTarget`. The target can enter a control's UI queue without exposing
Win32 or Direct2D types in this module.

Binding reads an initial value, subscribes to the model, reads a second snapshot,
and applies only newer non-zero revisions. `unbind()` disables new work, resets
the model subscription, and waits for callbacks already inside the binding to
finish. A binding requires the model and target to outlive it.
