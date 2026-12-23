# Settings and download demo

`settings_download_demo.cpp` builds a small desktop settings page from public
ViewFerry controls. It uses `Panel` for composition, `TextEdit` for the target
path, `ComboBox` for mirror selection, `Slider` for priority, `CheckBox` for a
retry option, and `ProgressBar` for a simulated download.

The status text is stored in `MutableValueModel`. `ValueBinding` delivers model
revisions to a `Label`, so the worker thread changes application state while the
label update still enters its owning UI queue through the public control API.

The task is simulated and does not access the network or the filesystem.

The root CMake file can register this source as `view_ferry_settings_download_demo`
when the example is promoted to the default example set.
