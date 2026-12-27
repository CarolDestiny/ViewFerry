# Linux X11 backend

**English** · [简体中文](zh/linux_x11.md) · [MainWindows API](README.md)

Build [Task Tally](../../../examples/button_demo.cpp) on Windows or Linux from
the same C++11 source. On Linux, each top-level window has its own XCB
connection and UI thread. Linux support is opt-in so servers and portable
module builds can still compile and run tests without X11 development files.

## Run the example

From the repository root on Ubuntu, install the development dependencies
and build the X11 tests. Xvfb and xauth are needed only for isolated tests.
Use a 24-bit virtual display for the pixel checks. Keeping the server alive
between the last disconnect and the next connection also makes rapid
open/close tests repeatable.

```bash
sudo apt-get install build-essential cmake ninja-build pkg-config libxcb1-dev \
  libxcb-keysyms1-dev libcairo2-dev libpango1.0-dev fonts-dejavu-core xvfb xauth
cmake -S . -B build/x11 -G Ninja -DVIEW_FERRY_X11=ON \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=11 -DCMAKE_CXX_EXTENSIONS=OFF
cmake --build build/x11
xvfb-run -a -s "-screen 0 1280x960x24 -nolisten tcp -noreset" \
  ctest --test-dir build/x11 --output-on-failure --no-tests=error
```

On a desktop with an X display, run `./build/x11/view_ferry_button_demo`.
Click **Mark task complete**, then widen the window and click the expanded
area. The count goes from 0 to 1 to 2. Space or Enter also activates the
focused button. Closing the top-level window releases the example.
`--smoke` uses an authorized semantic click with a hidden window and
checks the observed label, layout and shutdown. It still needs a display.

## What carries over

| Contract | Windows | Linux X11 |
| --- | --- | --- |
| Ownership | One thread and Win32 message loop per window | One thread polling XCB and an `eventfd` command queue per window |
| Synchronous calls | One message-only window per UI thread | Worker waits for its command. A local callback executes directly. |
| Controls | A child HWND per control | One drawable. Logical controls share ancestor clipping for painting and hit testing. |
| Presentation | Direct2D and DirectWrite | Native Cairo and Pango painters for [18 built-in controls](../../../docs/controls.md). A frame repaints the background and visible controls together. |
| Custom drawing | Public `on_draw` or Windows drawing extension | `Control::on_draw` uses the portable drawing surface. [CairoControl](../../control/docs/cairo_control.md) draws directly into the frame. Default controls keep their own native painters. |
| Focus and input | Native child focus and capture | Logical focus, dragging beyond the clip, wheel routing, context requests, keyboard navigation and text input. Hiding, disabling or detaching a subtree cancels its input. |
| Geometry | Outer screen position and client size | Client origin relative to the root screen. The window manager can adjust placement or size. Position uses signed 16-bit coordinates. Request sizes from 1 to 32767 per axis. |
| Shutdown | `WM_CLOSE` or `close()` | `WM_DELETE_WINDOW`, drawable destruction, broken X connection or `close()` |

`construct()` waits for the native resources. A missing display returns
`WINDOW_CREATION_FAILED` and leaves `EMPTY` so callers can retry. Both
backends reject synchronous calls from another window's UI thread. Keep
borrowed controls alive until detached. A closing window detaches its
controls and keeps observation history available. Call `wait_closed()` to
wait for that transition. Call `destruct()` from outside the UI thread to
stop and join it. The Linux backend finishes the Cairo device before
disconnecting XCB, including on a subsequent construction of the same object.

## Supported scope

- Both backends share layout constraints, themes, control identities, revision
  history, [filtered publication](../../../docs/protocol/observation_read_only.md)
  and [host-authorized Button clicks](../../../docs/protocol/observation_interaction.md).
  [`ObservationView`](../../observation_view/docs/README.md) reconstructs 13 built-in types on both platforms. Custom data needs a registered painter. The local control set
  is larger than the viewer’s built-in vocabulary.
- [Gallery](../../../examples/docs/README.md#control-gallery), [download manager](../../../examples/docs/settings_download_demo.md)
  and [field reader](../../../examples/text_edit_button_demo.cpp) run on X11.
  The [task station](../../../examples/docs/remote_station.md) is available with
  `VIEW_FERRY_BUILD_REMOTE_DEMO=ON`. Windows named pipes remain Windows-specific.
- Input uses XCB key symbols. It supports Shift, Caps Lock for Latin letters,
  Latin-1, Unicode key symbols and editing shortcuts. Complex keyboard layouts,
  native IME composition and a native Wayland backend remain open work.
- Copy and paste use the X11 `CLIPBOARD` selection. Direct text transfers are
  limited to 1 MiB and must fit a server request. The owner offers UTF-8 data.
  Reads accept `UTF8_STRING`, `text/plain;charset=utf-8` and legacy `STRING`.
  An unresponsive owner gets a 350 ms reply budget. Large incremental
  transfers and clipboard persistence after owner exit are outside this API.
- The single-level menu is clipped to the client area. It handles keyboard
  and mouse input and continues to dispatch queued model updates. Closing
  the window unwinds the menu before the anchor is released.
- `-DVIEW_FERRY_X11=OFF` keeps the portable build on Linux. There,
  `MainWindows::construct()` returns `WINDOW_CREATION_FAILED` regardless of
  `DISPLAY`. Use separate build directories for the two configurations.

## Installation and tests

The [quick start](../../../docs/quick_start.md) includes installation and
a separate build of the installed examples. The installed CMake package
rediscovers XCB, Cairo and Pango through pkg-config. Only the platform extension header needs Cairo types.
The exported target supplies its include path and feature macro.

[Window tests](../test/x11_lifecycle.cpp) cover failed creation, retry,
independent threads and worker updates during close and reattachment.
[Native tests](../test/x11_native.cpp) address only the test window and
read pixels after input, resize, clipping and background repaint. They also
verify that a click is observed before its callback updates the label.
