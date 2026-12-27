# ToggleSwitch

**English** · [简体中文](zh/README.md)

`view_ferry::ToggleSwitch` is a compact two-state switch. Its checked value is
available before and after attachment and publishes the `checked` observation
property. Windows draws the rounded track and thumb with Direct2D, and
Linux X11 draws them with Cairo. Releasing the pointer outside the control
cancels the click. Hiding, disabling or losing focus clears an active press.
The [X11 interaction test](../test/x11_interaction.cpp) covers those input
paths and the painted track.

Override the protected `on_toggled(bool checked) noexcept` to receive a
successful toggle from a mouse click or from Space or Enter while focused.
It runs on the owning UI thread after the checked value and its observation
are updated. The callback can read or set the value through the public API.
Initialization and programmatic writes skip the callback, including updates
from a model or a remote replica. Setting the same value again leaves the
observation revision unchanged.
