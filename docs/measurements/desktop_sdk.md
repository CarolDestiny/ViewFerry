# Desktop SDK verification

**English** · [简体中文](zh/desktop_sdk.md)

[Install](../quick_start.md) · [Control matrix](../controls.md) · [Run the Gallery](../../examples/docs/README.md#control-gallery) · [Build an archive](../../toolchain/package_sdk/README.md)

The Windows and X11 development packages use the sources at
[`3ffda66`](https://github.com/CarolDestiny/ViewFerry/commit/3ffda6697b9c28574ebe2fd1f659c7360cf71e38).
The SDK version is `0.1.0`. These are local Release builds. This checkpoint has no release tag. Recompile consumers with the
matching headers, toolchain and runtime.

## What to try

| Sample in `bin` | What to check |
| --- | --- |
| `view_ferry_control_gallery_demo` | Change theme and mirror, drag speed beyond both ends, start a background task repeatedly, then change the chart with the context menu. |
| `view_ferry_settings_download_demo` | Choose **Try 3 samples**, pause a task and close the manager. Pending tasks move to a compact window. Close it to stop the session. |
| `view_ferry_text_edit_button_demo` | Enter `你好世界` and press **Read field** twice. The label and both console lines show the same text. |
| `view_ferry_remote` | Use the [station launcher](../../examples/docs/remote_station.md) to run a host, two replicas and an Agent with disposable credentials. |

Append `.exe` on Windows. All 18 local controls have native painters on both
platforms. The [viewer](../../source/observation_view/docs/README.md) rebuilds
13 built-in types. It preserves the host's resolved child geometry and only
requests button actions that the host has explicitly authorized. A host can
withhold any field. Input in the reconstructed editors stays disabled.
See the [traffic measurements](remote_station.md#capability-list-cost).

## Automated checks

Each entry below is per configuration. The package jobs ran Debug and Release
separately. The Windows station uses an additional build with static OpenSSL.

| Job | Library and integration | Independent consumers | Rebuilt examples |
| --- | --- | --- | --- |
| [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/52062099265) | 160 default tests and 7 optional station checks | 4 | 8 plus the display probe |
| [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/52062099275) | 116 with X11 and the station, 60 with native windows off | 4 | 9 including the station |

[Drawing checks](https://github.com/CarolDestiny/ViewFerry/actions/runs/52062099234)
ran the visual scenes and CPU reference separately on Windows, Linux and
macOS. This checks drawing portability. Native window backends are Win32
and Linux X11.

The local `x11-debug` and `x11-release` presets each passed 110 tests with
the remote example off. The Linux builds with the station on each passed
116. The [native Gallery check](../../examples/gallery_x11_smoke.hpp) uses
a private Xvfb server, sends directed XCB events and reads back chart pixels.
The [popup test](../../source/main_windows/test/x11_popup_lifetime.cpp) covers
close requests, native destruction, hiding the owner and explicit teardown
while a menu is open. The [model test](../../source/list_view/test/x11_notifications.cpp)
pauses a callback while replacing a model, then writes during detach,
reattachment and shutdown.

A GCC 15.2 build with AddressSanitizer and UndefinedBehaviorSanitizer passed
116 tests with leak detection off. In a separate seven-test leak check,
the popup, input-routing and Gallery processes each reported 320 bytes in
three Fontconfig allocations at exit. A standalone font initialization
probe reproduced those allocations. Earlier runs with 1, 64 and 512 batches
showed no growth. No library code tears down process-wide font caches.

## Archive evidence

The two archives contain the optional remote example. They have 51 public
headers and 28 static ViewFerry libraries each. [Packaging](../../toolchain/package_sdk/README.md)
rechecks each regular file with its SHA-256 digest. Both archives were
extracted to directories containing spaces and Chinese characters. Their
examples were rebuilt from the extracted SDKs. The Windows checks used the
Visual Studio generator for the long path. The Linux rebuild passed all
nine tests in Xvfb. The archive checksums identify these specific local
builds. Separate compiler runs may produce different binaries.

| Archive | Files | Bytes | SHA-256 |
| --- | ---: | ---: | --- |
| `ViewFerry-0.1.0-windows-x64-msvc-3ffda66.zip` | 162 | 6,179,877 | `3e9ad17da8ed5fced7b4886d4854548dc8a92fd906d5fb2e98820ccc7ef843ee` |
| `ViewFerry-0.1.0-linux-x86_64-x11-3ffda66.tar.gz` | 134 | 2,086,356 | `d292ae2cf581a32e73838f164907a490ff6daf331d93357d9c855c3b02d267e7` |

Windows used MSVC 19.51 x64, dynamic CRT and static OpenSSL 3.6.3 for the
station. GCC 16.2 also compiled the Windows default suite, rebuilt examples
and C++11/17 consumers locally. Native Windows runs for this revision took
place on CI. Isolated desktop tests on an earlier build exposed [pixel readback limitations](windows_sdk.md) and
[intermittent menu timing failures](remote_station.md#relocated-packages-and-input-tests).
Repeated menu tests can still play a Windows notification sound on a private
desktop. Use a dedicated runner.

The Linux build used GCC 15.2 with C++11 on Ubuntu 26.04 under WSL 2.
The binaries need matching XCB, Cairo, Pango and C++ runtime libraries.
The station also needs `libssl.so.3` and `libcrypto.so.3`. Its local executable
references `GLIBCXX_3.4.32`. Rebuild from source on older distributions.
X11 native IME composition, large incremental clipboard transfers and
native Wayland remain outside [the supported scope](../../source/main_windows/docs/linux_x11.md#supported-scope).

## Physical release checks

- Use the [Windows display probe](../../toolchain/display_check/README.md)
  to record actual pointer capture, live resizing, frame intervals and
  mixed-scale monitor transitions. The local screens both reported 120 DPI.
  Software-driven messages and Xvfb cannot verify the physical displays.
- Run the [station between computers](../../examples/docs/remote_station.md).
  Record one local action, one permitted remote action, a denied action
  after revocation, a reconnect and host continuity after viewer exit.
  Windows and WSL exchanged roles on one machine during development.
  Physical network latency and loss remain unmeasured.
