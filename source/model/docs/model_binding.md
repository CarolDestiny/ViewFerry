# Model binding contract

This document defines the first binding contract between a `ValueModel` and a
value-bearing control. It is a design prerequisite for a public binding class.
The contract keeps model notifications independent from Win32, Direct2D, and a
specific control type.

## Required model seam

`ValueModel::revision()` and `ItemModel::revision()` expose the current revision
for an ordered initial snapshot. A binding reads the value and revision while
establishing its subscription. Existing custom model implementations remain
source-compatible because the base implementation reports zero until it is
overridden. A binding that needs revision ordering should require a nonzero
revision-capable implementation.

Before the revision seam was added, a binding would have needed one of these
equivalent operations:

- `revision()` returns the current revision under the model lock.
- `read()` returns the value and its revision in one operation.
- `subscribe()` returns a baseline revision together with the subscription.

The binding still reads the value after subscribing, then uses the revision to
discard an older callback that was already queued.

## Binding responsibilities

A binding owns its model subscription and a private observer proxy. The proxy
stores the most recent model revision and posts work to a target adapter. The
target adapter is responsible for entering the control's owning UI queue and
applying a value. It does not expose a window handle or a backend pointer.

The binding sequence is as follows.

1. Read the model value and current revision.
2. Subscribe the proxy.
3. Read the value and revision again.
4. Post the second snapshot to the target.
5. Ignore callbacks whose revision is less than or equal to the latest posted
   revision.

The second read closes the race between the initial read and subscription. A
value control may coalesce several pending notifications. The target reads the
latest model value when it processes a newer revision and applies the newest
revision only once.

## Cancellation and lifetime

`unbind()` first marks the binding inactive, then resets the model subscription.
The proxy counts callbacks that have entered its dispatch path. `unbind()` waits
for that count to reach zero before releasing the proxy and target references.
This handles the model's current rule that `ModelSubscription::reset()` stops
future callbacks but does not wait for a callback already in progress.

Queued UI work carries the binding generation. A queued task checks the active
flag and generation before reading or applying the model. A task from an older
generation becomes a no-op after rebind or unbind.

The model and target must outlive the binding. Destruction of either object is
not observable through the current model or control interfaces, so callers must
unbind before destroying them. The binding destructor performs the same wait as
`unbind()` and is `noexcept`.

## Revision rules

- A successful logical model mutation produces one revision.
- A notification with a revision less than or equal to the last queued revision
  is ignored.
- A gap in revisions causes the target task to read a fresh value. A value
  binding does not reconstruct intermediate values from the change history.
- A failed target application does not advance the applied revision. The
  binding records the error and a later notification or explicit retry may try
  again.
- Rebinding increments the generation before the old subscription is released.
  Old callbacks and queued tasks cannot update the new target.

## Acceptance tests

The first implementation must test these cases without a native window.

- The second snapshot wins when a writer mutates between the first read and
  subscription.
- Two worker threads can publish revisions in order and the target receives
  only the newest value after coalescing.
- A stale callback never overwrites a newer applied revision.
- `unbind()` returns only after an in-flight callback has left the proxy.
- A queued task from an old generation does not call the target after unbind or
  rebind.
- Destroying the binding after a model mutation does not call a detached target.
- A target error is returned through the binding diagnostics and does not mark
  the failed revision as applied.

The first public `ValueBinding` implementation is in `source/binding`. It uses
the target adapter contract described above and remains independent from a
control or renderer. A control adapter can enter its owning UI queue from
`ValueBindingTarget::apply_value()`.
