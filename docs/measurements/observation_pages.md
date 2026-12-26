# Windows observation history reads

**English** · [简体中文](zh/observation_pages.md)

This comparison follows the [history retention measurement](observation_retention.md).
The [standalone probe](../../toolchain/history_probe/main.cpp) links against the
installed Windows Release SDK and compares `observation_changes()` with
`observation_page()` for the same 200,000 retained updates.

## Workload and measurement

Each trial starts a fresh process and creates one hidden window with a
`ProgressBar`. The writer cycles through values 0 to 100 for 200,000 changes
and stops before either read begins. The two modes use the same baseline and
the same sequence of writes.

| Mode | Read pattern |
| --- | --- |
| Full | One call returns all 200,000 changes, held in one vector. |
| Paged | Each call returns up to 1,000 changes. The probe captures the endpoint `through` on the first call and passes it with the returned cursor on each subsequent call. It checks and releases each page before reading the next. |

The probe verifies the window and control identities, every revision,
property name, and value. The paged mode also verifies the cursor and
`has_more()` after each call. Both verify the last revision against a window
snapshot.

Private commit is `PrivateUsage` from `GetProcessMemoryInfo`. The probe
samples before reading, once per result while its vector is held, and after
the results are released. The reported read increase is the largest sampled
private commit during read minus the sample immediately before it. The
result vector capacity and the process-wide memory counters are measured
separately.

The API time is the sum of wall time spent inside read calls, including
synchronous dispatch to the window thread. The largest call is reported
separately. The full read-and-check measurement includes verification,
result disposal, and memory sampling.

## Results

On 2026-12-26, both modes passed three independent trials on Windows 11
build 26300, with the installed MSVC 19.51 x64 Release SDK. Every trial
verified revisions 11 through 200,010. One MiB is 1,048,576 bytes.

| Measure per trial | Full | Paged |
| --- | ---: | ---: |
| API calls | 1 | 200 |
| Largest result and vector capacity, records | 200,000 | 1,000 |
| Record storage at largest capacity, bytes | 33,600,000 | 168,000 |
| Private commit increase while holding a result | 32.113 MiB | 0 MiB sampled |
| Total API time, median (range) | 7.503 ms (7.112–10.124) | 8.020 ms (6.956–12.731) |
| Longest individual API call, median (range) | 7.503 ms (7.112–10.124) | 0.167 ms (0.149–0.246) |
| Read with verification and sampling, median (range) | 18.100 ms (16.986–20.925) | 16.695 ms (14.195–20.735) |

Private commit before reading was 36.383–36.750 MiB across all six trials.
The full read added 33,673,216 bytes in each trial. With paging, the highest
sample while a page was held matched the before-read private commit in all
three trials. Each page still held a 168,000-byte record buffer, which can use
memory already committed to the process. Paging reduced the record storage
held at one time and shortened individual calls. The time ranges for reading
the complete history overlapped.

Both modes retained the whole window history in the host. The measurements
cover short numeric values and local reads of a stopped writer. They sample
process memory at call boundaries and exclude other workloads, such as text
changes, transport, and concurrent writers.

The six raw trials are recorded in `build/pages-history/reads.log`. Both
original modes also passed on the older `f66f870` SDK, with output in
`build/pages-history/legacy.log`.

## Reproduce

From the repository root, use the matching MSVC developer shell and a
[private desktop launcher](../../toolchain/isolated_ctest/README.md).
If you already have an installed Release SDK with the page API, point
`$sdk` to it and skip its build and install steps.

~~~powershell
$sdk = Join-Path (Get-Location) 'build/pages-history/ViewFerry SDK'
cmake -S . -B build/pages-history/sdk-build -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=cl -DBUILD_TESTING=OFF `
    -DVIEW_FERRY_BUILD_EXAMPLES=OFF -DVIEW_FERRY_INSTALL=ON
cmake --build build/pages-history/sdk-build --parallel 4
cmake --install build/pages-history/sdk-build --prefix $sdk
cmake -S toolchain/isolated_ctest -B build/pages-history/launcher -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=cl
cmake --build build/pages-history/launcher
cmake -S toolchain/history_probe -B build/pages-history/probe -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=cl `
    -DVIEW_FERRY_HISTORY_PAGE_PROBE=ON "-DCMAKE_PREFIX_PATH=$sdk"
cmake --build build/pages-history/probe
& .\build\pages-history\launcher\isolated_ctest.exe build/pages-history/reads.log `
    (Get-Command ctest).Source --test-dir build/pages-history/probe `
    -R '^history\.(full|paged)$' --repeat until-fail:3 -V
~~~

The `VIEW_FERRY_HISTORY_PAGE_PROBE` option is off by default. A consumer
using an earlier SDK can still build the original `unread` and `polling`
modes.
