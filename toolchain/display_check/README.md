# Windows display check

**English** · [简体中文](zh/README.md)

The display check runs an actual ViewFerry window with the default Windows slider and progress bar. A background thread advances the progress bar every 16 ms. Close the window to save the measurements.

## Run the check

In an installed Windows SDK, run `bin/view_ferry_display_check.exe`. The file path appears in the terminal and defaults to a dated report in the Windows temporary directory. To save in another location, supply `--report`.

~~~powershell
& '.\bin\view_ferry_display_check.exe' --report "$PWD\display check.txt"
~~~

From a source checkout, build the `view_ferry_display_check` target. A Windows package installed from the build includes the executable and this guide. The report is written through a temporary sibling file. An existing report is replaced only after the new file has been written and flushed.

~~~powershell
cmake -S . -B build/display -DBUILD_TESTING=ON
cmake --build build/display --config Release --target view_ferry_display_check
~~~

## Build with the installed SDK

The source folder can also build against an installed Windows SDK that provides the slider edit callback. This build uses public headers from the SDK and the Win32 APIs.

~~~powershell
$sdk = 'D:/SDK/ViewFerry'
cmake -S "$sdk/share/ViewFerry/toolchain/display_check" -B build/display-sdk "-DCMAKE_PREFIX_PATH=$sdk"
cmake --build build/display-sdk --config Release
~~~

The repository build measures the exact native ProgressBar draw callback through a diagnostic adapter. The SDK build samples the current value and brackets invalidated `WM_PAINT` handling. Its report labels that measurement explicitly. Both use the built-in slider and progress bar, and both measure completed application paints.

## Collect the physical observations

1. Let the progress bar run for three seconds without moving the window.
2. Press and hold the slider thumb. Leave the slider vertically, then move the pointer left and right while it remains outside the slider. Release outside. Check that the thumb follows the horizontal motion and stops responding after the release.
3. Drag a window edge continuously for at least three seconds. Keep the progress bar visible and watch whether it keeps advancing. Repeat from another edge if the operating system snaps the window during the first drag.
4. Move the window by its title bar onto a display with a different Windows scaling factor. Check that the slider and bar still draw correctly and repeat the slider gesture on the new display. One display, or two displays with equal scaling, leaves cross-monitor DPI uncovered.
5. Close the window and save the report along with any visible glitches and the hardware or driver details that matter for reproducing them.

## Read the report

The pointer section shows capture after press, move messages delivered outside, changes to the slider value, and whether capture was released outside. The motion section records before and after client sizes, duration, accepted progress updates, and progress values that reached a completed paint. Sustained resize coverage requires a completed edge gesture of at least one second that changes the client size. The DPI section includes reported DPI, monitor identifiers, and the system's suggested outer size.

The timing tables give the sample count, nearest-rank p50 and p95, and longest interval for each phase. Native draw start is the progress bar's native painter callback. Application paint completion is the return from handling `WM_PAINT` after that painter and Direct2D submission. Repeated paints of an unchanged progress value are counted separately from the cadence of changed values. Windows compositor presentation and physical display scanout remain unmeasured. The tool retains the first 18,000 completed paints and reports omitted records.

## Automated check

The `toolchain.display_check` CTest uses an isolated desktop. It exercises the report writer, captures a directed drag and resizes a real test window. It can also move the test window programmatically to a second display and record a DPI notification when scaling differs. The smoke report marks physical input, physical resize, and visible cross-monitor appearance as uncovered. In a source checkout, the private desktop launcher is under `toolchain/isolated_ctest`. Use it when running `--smoke` directly.
