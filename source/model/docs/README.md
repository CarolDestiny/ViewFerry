# ViewFerry models

**English** · [简体中文](zh/README.md)

[Public contract](../include/view_ferry/model.hpp) · [Binding](model_binding.md) · `ViewFerry::model`

`MutableValueModel` stores one typed value. `MutableItemModel` stores ordered
rows with a key, text and enabled flag. Both support worker threads, release
the model lock before calling observers, and retain change metadata in memory.

## Reading a consistent version

```cpp
ErrorCode ValueModel::snapshot(ModelValue& value, ModelRevision& revision) const noexcept;
ErrorCode ItemModel::snapshot(std::vector<ModelItem>& items, ModelRevision& revision) const noexcept;
```

Include [item_model.hpp](../include/view_ferry/item_model.hpp) for complete
rows. A successful call returns the value or rows and their revision together.
The built-in models copy both under one lock. A failed read leaves both
outputs unchanged. Allocation failure returns `OUT_OF_MEMORY`.

Custom models can override `snapshot()`. The default checks `revision()`
before and after a read, tries up to four times and returns `INVALID_STATE`
if writers prevent a stable read. A custom model that always reports zero
must provide its own consistency guarantee. Rebuild consumers after changing
virtual interfaces.

## Changes and cancellation

- A logical mutation adds one revision. Repeating a value leaves the revision
  unchanged. `changes_since()` returns ordered metadata, not historical values.
  The current history has no retention limit.
- Writers deliver notifications synchronously after unlocking. Concurrent
  writers may reach an observer concurrently or out of order. Read a snapshot
  for current data and use the model history for ordered changes.
- `ModelSubscription::reset()` blocks new entries and waits for callbacks
  already executing on other threads. A callback may reset itself. Its current
  stack must return before the observer is destroyed. Cancellation never holds
  the model lock. Do not wait on a thread that a callback needs to finish.
- Give each token one owner. Serialize replacement, move, reset and destruction
  of that token. Keep the observer alive until reset completes. Stop model
  writers before destroying a model.
