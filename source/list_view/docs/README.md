# ListView

`ViewFerry::ListView` presents the current snapshot of an `ItemModel`.
The model is borrowed and must outlive the ListView binding. Model callbacks
reload the snapshot and invalidate the control on the owning UI thread.

The public contract supports model assignment, explicit refresh, selection, and
readback of the selected item. `NO_SELECTION` represents an empty or unselected
list.
