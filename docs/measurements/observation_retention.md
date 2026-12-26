# Windows observation history retention

**English** · [简体中文](zh/observation_retention.md)

This follow-up to the [Windows release review](windows_release_review.md)
measures the cost of retaining every revision in a hidden window. It uses the
relocated `f66f870` Release SDK built with MSVC 19.51 x64 on Windows 11
build 26300. The
[probe](../../toolchain/history_probe/main.cpp) builds independently with
`find_package(ViewFerry CONFIG REQUIRED)` and uses only public headers.

## Workload and checks

Each mode runs in a fresh process. It constructs, closes, and destroys a
hidden window twice on the same `MainWindows` object. Each window has one
`ProgressBar`. The probe cycles its value from 0 to 100 and writes 200,000
changes per window at about 10,000 writes per second. The window then remains
idle for five seconds before the final read.

| Mode | Reads during writes |
| --- | --- |
| Unread | Captures the baseline with `observation_snapshot()` before writing. Makes no history requests during writes. |
| Polling | Captures the baseline with `observation_subscribe()` and reads after every 1,000 writes, advancing the cursor after each successful verification. |

Both modes read all 200,000 changes from the original baseline after the
idle interval. The probe checks the source window and control, contiguous
revisions, property names and values, and the final snapshot revision.
Reopening must give a fresh window identity and the same initial revision
count. The CTest cases run serially with a limit of 180 seconds per process.
The probe fails if any sample exceeds 256 MiB of private committed memory.

## Results

On 2026-12-26 both tests passed in 100.28 seconds. Across four window lifetimes, the final
reads verified 800,000 changes. Each lifetime reached revision 200,010,
including the first 10 revisions produced by attachment. All polling batches
also contained their expected 1,000 consecutive changes.

The table shows private committed memory in the first lifetime of each process.

| Writes | Elapsed, approx. | Unread (MiB) | Polling (MiB) |
| ---: | ---: | ---: | ---: |
| 0, attached | 0 s | 1.30 | 1.31 |
| 25,000 | 2.5 s | 7.59 | 8.07 |
| 50,000 | 5 s | 13.07 | 13.55 |
| 75,000 | 7.5 s | 18.00 | 18.48 |
| 100,000 | 10 s | 25.40 | 25.89 |
| 125,000 | 12.5 s | 25.40 | 25.89 |
| 150,000 | 15 s | 36.50 | 36.98 |
| 175,000 | 17.5 s | 36.50 | 36.98 |
| 200,000 | 20 s | 36.50 | 36.98 |
| 200,000, after idle | 25 s | 36.50 | 36.98 |

The step increases are consistent with the capacity of the host's change
vector growing. The full read added about 32.1 MiB of private commit for the
caller-owned copy. An `ObservationChange` occupies 168 bytes in this SDK.
Releasing the copy returned private commit to the level at the end of writes.
Most of the remaining memory stayed committed after `close()` and
`wait_closed()`. `destruct()` released the runtime and the bulk of its memory.
The second lifetime in each process followed the same pattern.

| Mode and lifetime | After idle (MiB) | Full copy held (MiB) | After close (MiB) | After destruction (MiB) |
| --- | ---: | ---: | ---: | ---: |
| Unread, first | 36.50 | 68.61 | 34.60 | 1.27 |
| Unread, second | 36.40 | 68.51 | 36.40 | 3.07 |
| Polling, first | 36.98 | 69.09 | 34.61 | 1.27 |
| Polling, second | 36.88 | 68.99 | 34.51 | 1.18 |

Frequent reads and five seconds without writes left the retained history
available in full. This matches the [observation retention contract](../../source/observation/docs/README.md#model).
A continuously running window can accumulate private commit as revisions grow.
A caller requesting all changes from an old cursor can briefly add a second
copy of those records. These measurements cover short numeric values in one
control, four roughly 25-second lifetimes, and local calls. Long strings,
simultaneous windows, UI presentation, and transport buffers remain outside
the measured workload. The samples can miss intervening peak commit.

## Reproduce

Run the following from the repository root in an MSVC developer shell.
To reproduce the baseline, point `$sdkSource` to a separate checkout of
`f66f870`. To use an existing SDK, point `$sdk` to the installation directory
and skip its configuration, build, and install commands. The probe rejects
the input desktop before creating a window. [Launcher usage](../../toolchain/isolated_ctest/README.md)

```powershell
$sdkSource = (Get-Location).Path
$sdk = Join-Path (Get-Location) 'build/history-unit/ViewFerry SDK'
cmake -S $sdkSource -B build/history-unit/sdk-build -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=cl -DBUILD_TESTING=OFF `
    -DVIEW_FERRY_BUILD_EXAMPLES=OFF -DVIEW_FERRY_INSTALL=ON
cmake --build build/history-unit/sdk-build
cmake --install build/history-unit/sdk-build --prefix $sdk
cmake -S toolchain/isolated_ctest -B build/history-unit/launcher -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=cl
cmake --build build/history-unit/launcher
cmake -S toolchain/history_probe -B build/history-unit -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=cl "-DCMAKE_PREFIX_PATH=$sdk"
cmake --build build/history-unit
& .\build\history-unit\launcher\isolated_ctest.exe build/history-unit/isolated.log `
    (Get-Command ctest).Source --test-dir build/history-unit -V
Get-Content -LiteralPath build/history-unit/isolated.log
```

The output includes elapsed milliseconds, updates, revisions, private bytes,
and working-set bytes. The private bytes column is `PrivateUsage` from
`GetProcessMemoryInfo`. It covers the full process, including heap and Windows
runtime overhead. The table values are in MiB, with 1 MiB equal to 1,048,576
bytes. The repository launcher subsequently passed its smoke test under
MSVC 19.51 and MinGW GCC 16.2. The MSVC launcher reran the polling case in
50.11 seconds with both histories verified.
