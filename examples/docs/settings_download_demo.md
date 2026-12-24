# Settings and download demo

**English** · [简体中文](zh/settings_download_demo.md)

Build and launch from the repository root.

```powershell
cmake --preset release
cmake --build --preset release --target view_ferry_settings_download_demo
build\release\view_ferry_settings_download_demo.exe
```

Enter a destination, type a mirror name or open the list with F4, and choose
priority and retry preferences. Each run records those settings. Transfers
are simulated at a fixed cadence. Priority and retry are recorded only.
The demo performs no network or file operations.

[Public controls](../settings_download_demo.cpp) compose the panel.
[ValueBinding](../../source/binding/docs/README.md) forwards status and
progress to a label and progress bar. The worker inserts each completed
entry into a `MutableItemModel`. The `ListView` follows it automatically.
The button enables again after each run.

Run `ctest --preset release -R examples.settings_download` for the hidden
`--smoke` check of the editable mirror, final progress, status and history.
