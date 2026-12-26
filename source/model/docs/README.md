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

## Editing or removing a row from a snapshot

```cpp
ErrorCode MutableItemModel::update_if_revision(std::size_t index,
                                               const ModelItem& item,
                                               ModelRevision expected,
                                               ModelChange& change) noexcept;
ErrorCode MutableItemModel::remove_if_revision(std::size_t index,
                                               ModelRevision expected_revision,
                                               ModelChange& change) noexcept;
```

Use the row index and revision from the same `snapshot()` when applying an
edit or removal. `MutableItemModel` checks the expected revision under the
same lock that commits the change. A different model revision returns
`INVALID_STATE`, even if the change affected a different row. Read a new
snapshot and resolve the intended item by its stable key before retrying.
Reading a new revision alone cannot validate an earlier index. A matching
revision with an invalid index returns `MODEL_INDEX_OUT_OF_RANGE`.

A changed row or a removal commits one revision and notifies after releasing
the lock. `remove_if_revision()` records `REMOVE` with `change.count == 1`.
Updating an identical row at a matching revision succeeds with
`change.count == 0` and creates no history or notification. A failed call
preserves `change`, the model data, and its history. The unguarded `update()`
and `remove()` still use the current row at the given index.

## Changes and cancellation

- A logical mutation adds one revision. Repeating a value leaves the revision
  unchanged. `changes_since()` returns ordered metadata, not historical values.
  The current history has no retention limit. Built-in models and
  `ModelChangeSource` read directly from the requested offset. With room in
  the output vector, a read of the last `k` changes reuses its storage and
  copies only `k` records. The current revision returns an empty vector.
  A future revision returns `INVALID_ARGUMENT`. Failed reads preserve the
  previous output.
- Built-in models deliver notifications synchronously after unlocking. Concurrent
  writers can call the same observer concurrently. Concurrent and reentrant
  writes can deliver notifications out of order. Use a snapshot for current
  data and the model history for ordered changes.
- Each built-in callback borrows a stable copy of its committed change for
  the duration of the call. Keep separate write outputs if a reentrant write
  and its caller both need their result afterwards.
- `ModelSubscription::reset()` blocks new entries and waits for callbacks
  already executing on other threads. A callback may reset itself. Its current
  stack must return before the observer is destroyed. Cancellation never holds
  the model lock. Do not wait on a thread that a callback needs to finish.
- Give each token one owner. Serialize replacement, move, reset and destruction
  of that token. Keep the observer alive until reset completes. Stop calls to
  a model and let its callbacks return before destroying it. Destroying a
  built-in model deactivates outstanding tokens.

## Subscriptions for custom models

Keep one `ModelChangeSource` per `ValueModel` or `ItemModel`. The application
owns its data and forwards `subscribe`, `revision` and `changes_since` to
the source. See the [C++11 installed consumer](../../../toolchain/installed_consumer/custom_model.cpp)
for a counter with `ValueBinding` and an editable row shared by `ListView`,
`Menu` and `ComboBox`.

```cpp
ErrorCode ModelChangeSource::subscribe(ModelObserver& observer,
                                       ModelSubscription& token) noexcept;
ErrorCode ModelChangeSource::record(ModelChange& change) noexcept;
ErrorCode ModelChangeSource::notify_through(ModelRevision revision) noexcept;
ModelRevision ModelChangeSource::revision() const noexcept;
ErrorCode ModelChangeSource::changes_since(
    ModelRevision after, std::vector<ModelChange>& result) const noexcept;
```

Prepare any fallible changes first. Validate the integer type before this
example. Hold the same model mutex for reads, revision queries and writes.
Inside the lock, skip unchanged values, call `record`, then commit the new
data with a non-throwing assignment or swap. After unlocking, call
`notify_through` with the revision returned by `record`.

```cpp
ModelChange next;
next.kind = ModelChangeKind::VALUE;
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (value_ == value.integer_value) {
        next.revision = changes_.revision();
        change = next;
        return ErrorCode::SUCCESS;
    }
    next.count = 1;
    const auto status = changes_.record(next);
    if (status != ErrorCode::SUCCESS) {
        return status;
    }
    value_ = value.integer_value;
    change = next;
}
return changes_.notify_through(next.revision);
```

- `record` stores metadata, assigns the next revision starting at 1 and
  never calls observers. Unknown kinds and a zero count except for `RESET`
  return `INVALID_ARGUMENT`. A failed record preserves the input and history.
  Revision overflow returns `MODEL_REVISION_EXHAUSTED`. Storage allocation
  failure returns `OUT_OF_MEMORY`. An empty or unallocated source reports 0.
- `notify_through` releases every revision up to the argument for delivery.
  The first dispatcher calls observers outside the source lock, in order.
  Concurrent and reentrant writers can return while that dispatcher finishes
  their notifications. Repeated or older requests succeed without duplicates.
  Never notify past a write that still holds the model lock.
- `changes_since` returns all later records, including those awaiting
  delivery. Both methods reject future revisions with `INVALID_ARGUMENT`.
  Failed history reads leave the output unchanged. History grows for the
  lifetime of the source.
- Subscribe without holding the model lock. Replacing a token cancels its
  previous registration first, so allocation failure can leave it empty.
  New observers receive only changes recorded after registration. Subscribe
  before taking an initial snapshot. The cancellation rules above apply
  during delivery. Stop all callers and let callbacks return before destroying
  the source. Destruction deactivates outstanding tokens.
