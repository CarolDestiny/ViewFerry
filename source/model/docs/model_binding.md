# Model binding contract

**English** · [简体中文](zh/model_binding.md)

## Value delivery

[ValueBinding](../../binding/docs/README.md) reserves one dispatcher before
subscribing and reads a [snapshot](README.md) after subscription. A write
during setup marks the binding pending. One dispatcher calls the target
outside the binding lock, then reads again if another write arrived. A
reentrant write cannot enter the target recursively. Nonzero revisions at or
below the last successful revision are skipped.

## Item delivery

[ItemBinding](../../binding/docs/README.md) shares the value dispatcher and
cancellation rules. The menu adapter applies the complete command list
synchronously. The writer can wait for the owning UI thread. Arrange
unbinding on the application thread before destroying the model or menu.

[ListView](../../list_view/docs/README.md) subscribes before taking its first
snapshot. A Win32 writer marks the view dirty and posts a refresh without
waiting for a UI call. The UI thread or a synchronous query consumes the
current snapshot. A detached list keeps its subscription. Reattachment
synchronizes the rows and the selected key.

## Lifetime

The binding and the list borrow their models. Unbind or clear the model before
destroying the borrowed object. Both paths stop notification delivery before
destroying the observer. Coalescing can skip visual states. Every committed
change remains queryable through `changes_since()`.
