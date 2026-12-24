# Windows shutdown and input fixes

**English** · [简体中文](zh/windows_stabilization.md)

The [first review](windows_release_review.md) found five failures in twelve
independent probes. All twelve passed in both Debug and Release against the
relocated [f66f870](https://github.com/CarolDestiny/ViewFerry/commit/f66f870fd5654a2875615ec9927369b99291fa0f)
SDK. The manager now exits when the user closes it with the new-task form's
Mirror menu open. No version or release tag has been assigned.

## Changes and observable behavior

| Finding | Fix | Regression |
| --- | --- | --- |
| S1 · Lost requests | One message-only HWND serves each UI thread. Posted messages wake a private queue and contain no caller pointers. The queue outlives the visible window. The dispatcher takes one command before invoking application code and cancels outstanding work if the pump exits. | [Menu, move, resize and scope exit](../../source/main_windows/test/modal_loop.cpp), [interrupted local pump](../../source/main_windows/test/user_close.cpp) |
| S2 · Early close notification | Windows signals `wait_closed()` at parent `WM_NCDESTROY`, after child callbacks and detachment. `CLOSING` can be observed earlier. Serialize final destruction after callers and waiters return. | [Three waiters and four pending title reads](../../source/main_windows/test/close_order.cpp), [lifecycle rules](../../source/main_windows/docs/README.md#wait_closed) |
| S3 · Public interface | Eight model and observation headers follow the two-level declaration convention. The [Control](../../source/control/docs/README.md), [Dialog](../../source/dialog/docs/README.md) and [state query](../../source/main_windows/docs/README.md#state) references explain lifetime and error behavior. | GCC C++11 and C++17 compiled all 39 headers independently. |
| Nested scrolling | Vertical wheel delivery starts under the pointer within the same window and bubbles once at a boundary. Keyboard focus stays put. | [Half notches across recipients and nested limits](../../source/scroll_view/test/responsive.cpp) |
| Embedded build | Windows builds ViewFerry statically even in a shared-library host. The parent retains its library setting. | [Host configuration](../../toolchain/embedded_consumer/CMakeLists.txt) and MSVC builds with both settings |

In a live menu `set_title()` completed with the popup still visible.
Explicit `close()` and `destruct()` returned `INVALID_STATE` during the
control callback and dismissed the menu. The owner can retry after the
callback returns. The C++ destructor waits for cleanup if the popup is
still open when the window leaves scope.

In the 844 × 600 Gallery, the input field kept focus. A wheel notch at the
preview used to move the outer page by 48 units. After the fix, the preview
moved by 48 and the page stayed put. The next notch sent directly to the
preview reached its 55-unit limit.

## Checks on 2026-12-24

Windows 11 build 26300, x64, MSVC 19.51 and GCC 16.2. The local launcher
used non-input desktops and targeted HWND messages. No physical input
was injected.

| Check | Debug and Release, per configuration |
| --- | --- |
| Relocated MSVC SDK | 39 headers, 27 libraries, 10 executables. Two standalone consumers, six installed runs and six rebuilt example tests passed. |
| Independent installed audit | 12/12, up from 7/12. The original test bundle was unchanged. |
| [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51524070117) | 106/106, both external consumers and six rebuilt example tests passed. |
| [Linux CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51524070100) and [drawing CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51524070342) | 51/51 X11 and 44/44 portable. Drawing checks passed on Windows, Linux and macOS. |
| Focused repeats | Nine GCC tests, five passes each. The ComboBox test now waits for the actual native highlight before confirming a row. |
| Full local GCC run | 98/106. The same seven pixel checks as the baseline failed on the isolated desktop. The 36-window stress case exceeded CTest's 10-second limit. Run separately with MSVC it completed in 42.8 s Debug and 48.7 s Release. |

To exercise the regressions, build the [Windows tests](../CONTRIBUTING.md)
and run the following in a test desktop. The popup test opens real windows
and gives the manager 30 seconds to shut down.

```powershell
ctest --preset release -R 'main_windows\.(modal_|close_order|user_close)|combo_box\.interaction|scroll_view\.responsive|settings_download_popup_close|embedded_host_shared' --output-on-failure
```

## Remaining release work

The next SDK check is an independently implemented model that can subscribe
and cancel using only installed public headers. The public ContextMenu,
native custom drawing extension, version policy, long-running history
retention measurements and physical display checks remain open. The current
tests do not establish frame rate, physical pointer capture or cross-monitor DPI.
