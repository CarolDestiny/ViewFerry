# ViewFerry model module

The model module provides thread-safe, revisioned data contracts for controls.
`ValueModel` represents one editable or read-only value. `ItemModel` represents
ordered items used by selection, list, and menu controls.

`MutableValueModel` and `MutableItemModel` provide the built-in editable
implementations. Successful mutations advance a monotonic revision and notify
subscribers after the model lock is released. A subscription reset prevents new
callbacks from starting. A callback already in progress requires its observer
to remain alive until the callback returns.

The module depends only on `ViewFerry::error` and has no backend or UI-thread
dependency. Controls are responsible for posting model changes to their owner
UI thread and may coalesce pending repaint requests.

The planned value-binding contract is documented in
[model_binding.md](model_binding.md).
