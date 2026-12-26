# CheckBox

**English** · [简体中文](zh/README.md)

`view_ferry::CheckBox` is a two-state check control. It exposes UTF-8 label text
and a checked value through synchronous, thread-safe requests. The Win32 backend
draws the box, check mark, and label with Direct2D and DirectWrite.

The observation type is `check_box`. Attached controls publish `text` and
`checked` properties.

Override the protected `on_toggled(bool checked) noexcept` to receive a
successful toggle from a mouse click or from Space or Enter while focused.
It runs on the owning UI thread after the checked value and its observation
are updated. The callback can read or set the value through the public API.
Initialization and programmatic writes skip the callback, including updates
from a model or a remote replica. Setting the same value again leaves the
observation revision unchanged.
