# Install ViewFerry and build your first window

**English** · [简体中文](zh/quick_start.md)

## Linux X11

Task Tally uses the same source as the Windows button example. Run these
commands from the checkout on Ubuntu. The installed SDK uses pkg-config to
find the same development libraries when you build your application.
Use Xvfb for isolated tests, or launch `./build/x11/view_ferry_button_demo`
on your X display and click **Mark task complete**.

```bash
sudo apt-get install build-essential cmake ninja-build pkg-config libxcb1-dev \
  libxcb-keysyms1-dev libcairo2-dev libpango1.0-dev fonts-dejavu-core xvfb xauth
cmake -S . -B build/x11 -G Ninja -DVIEW_FERRY_X11=ON \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=11 -DCMAKE_CXX_EXTENSIONS=OFF
cmake --build build/x11
xvfb-run -a -s "-screen 0 1280x960x24 -nolisten tcp -noreset" \
  ctest --test-dir build/x11 --output-on-failure --no-tests=error
```

```bash
sdk="$PWD/build/ViewFerry X11 SDK"
cmake --install build/x11 --prefix "$sdk"
cmake -S "$sdk/share/ViewFerry/examples" -B build/x11-apps -G Ninja \
  -DCMAKE_PREFIX_PATH="$sdk" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=11
cmake --build build/x11-apps
xvfb-run -a "$sdk/bin/view_ferry_button_demo" --smoke
xvfb-run -a -s "-screen 0 1280x960x24 -nolisten tcp -noreset" \
  ctest --test-dir build/x11-apps --output-on-failure --no-tests=error
```

On an X display, run the Gallery or the simulated download manager.

```bash
"$sdk/bin/view_ferry_control_gallery_demo"
"$sdk/bin/view_ferry_settings_download_demo"
```

Both SDKs provide the same 18 built-in controls. The Gallery
draws its sample chart with Cairo. The download manager operates on
simulated tasks. Set `VIEW_FERRY_X11=OFF` to build without native windows.

## Windows

Use Windows, CMake 3.21 or newer, Ninja and a compiler with Win32, Direct2D
and DirectWrite development files. Use one compiler, architecture, runtime
and build configuration per install directory. For MSVC, open an x64
developer PowerShell. For MinGW, keep that toolchain's `bin` directory first
on `PATH` so its runtime DLLs are available.

When Ninja generates a linker response file, a long non-ASCII installation
path can trigger MSVC `LNK1181`. Try a short ASCII prefix or use the Visual
Studio generator and specify `--config Release` for build and install.

## Install from source

Run these commands from the ViewFerry checkout. If you have an installed
package, set `$sdk` to its absolute root directory and skip this step.

```powershell
$sdk = Join-Path $PWD 'build\ViewFerry SDK'
cmake -S . -B build/sdk -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/sdk
cmake --install build/sdk --prefix "$sdk"
```

This builds static libraries and the Windows examples. Add
`-DVIEW_FERRY_BUILD_EXAMPLES=OFF` at configure time for a library-only install.
`BUILD_TESTING=OFF` leaves the internal C++20 toolchain probe out of the build.
The public targets require C++11. MSVC's oldest selectable mode is C++14.

To try the installed apps, run `& "$sdk\bin\view_ferry_control_gallery_demo.exe"`
or `& "$sdk\bin\view_ferry_settings_download_demo.exe"`. Choose **Try 3 samples**
in the manager to see queueing and retries. These transfers stay in memory.

Run `& "$sdk\bin\view_ferry_read_only_demo.exe"` to open a host and a second,
read-only process. Keep `view_ferry_read_only_viewer.exe` beside the host.
Pause the transfer or resize the host. Only shared controls appear on the
right. Add `--smoke` for a hidden run with gap recovery and byte counts.

Run `& "$sdk\bin\view_ferry_interaction_demo.exe"` for a host, a controller
and a read-only viewer. Record an approval on each interactive window, then
choose **Run Agent** on the host. The same callback runs three times.
Use `--smoke` to exercise a dropped reply and safe recovery.

## Link an independent application

Create a folder named `hello` under your current working directory. Keep the
following two files in that folder. No ViewFerry source paths are needed.

**hello/CMakeLists.txt**

```cmake
cmake_minimum_required(VERSION 3.21)
project(HelloViewFerry LANGUAGES CXX)
find_package(ViewFerry CONFIG REQUIRED)
add_executable(hello main.cpp)
target_link_libraries(hello PRIVATE ViewFerry::main_windows ViewFerry::button)
```

The current CMake package uses the development version `0.1.0`. To pin the
SDK version, use `find_package(ViewFerry 0.1.0 EXACT CONFIG REQUIRED)`.
The package checks version-qualified requests using CMake's `ExactVersion`
policy. This development version carries no ABI compatibility guarantee.

**hello/main.cpp**

```cpp
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>

class HelloButton final : public view_ferry::Button {
protected:
    void on_click(const view_ferry::ButtonClickEvent&) noexcept override {
        (void)set_text("Hello from ViewFerry");
    }
};

int main() {
    constexpr auto OK = view_ferry::ErrorCode::SUCCESS;
    HelloButton button;
    view_ferry::MainWindows window;
    if (window.construct() != OK || window.set_size(320, 120) != OK ||
        button.set_text("Click me") != OK ||
        button.set_position({24, 24}) != OK ||
        button.set_size({240, 44}) != OK || window.attach(button) != OK ||
        window.show() != OK || window.wait_closed() != OK) {
        return 1;
    }
    return window.destruct() == OK ? 0 : 1;
}
```

Run these commands from the directory containing `hello`.

```powershell
cmake -S hello -B build/hello -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$sdk"
cmake --build build/hello
.\build\hello\hello.exe
```

Click the button to change its caption. Close the window to exit.
`wait_closed()` waits on the calling thread while the window processes input
on its own UI thread. The button is declared first so it outlives the window.

## Rebuild the installed examples

```powershell
cmake -S "$sdk\share\ViewFerry\examples" -B build/apps -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$sdk"
cmake --build build/apps
ctest --test-dir build/apps --no-tests=error --output-on-failure
```

The eight default Windows tests cover Task Tally, the field reader, the Gallery, the manager, the
read-only pair and the interaction demo. The manager checks keyboard-only
task entry and shutdown with a real popup. Run them on a test desktop.
The default install places headers in `include/view_ferry`, package files in
`lib/cmake/ViewFerry` and example sources in `share/ViewFerry/examples`.
You can move the entire directory. Update `$sdk` and configure in a new build
directory to avoid reusing a cached `ViewFerry_DIR`. For a custom library
directory, set `ViewFerry_DIR` to the folder containing `ViewFerryConfig.cmake`.

## Optional task station

If the SDK includes `bin/view_ferry_remote.exe` or `bin/view_ferry_remote`,
run this command in the extracted directory. Use Python 3.9+ and the OpenSSL 3
command line tool. On Linux, use `python3`. The host, read-only viewer and
controller connect through loopback. An Agent completes a task. Close the host
to finish. The launcher separates credentials in temporary directories.

```text
python share/ViewFerry/examples/remote/demo.py
```

To build this example, set `-DVIEW_FERRY_BUILD_REMOTE_DEMO=ON` and supply
OpenSSL 3 development files. Local GUI applications have no OpenSSL dependency.
On Windows, run `bin/view_ferry_display_check.exe` to record pointer capture,
paint intervals and DPI transitions. See `display_check/README.md` beside
this guide in the installed SDK.
