# Win32 Panel paint benchmark

**English** · [简体中文](zh/README.md) · [First A/B runs](measurements.csv)

This standalone program measures paint submission for plain
[Panel](../../source/panel/docs/README.md) controls. It uses private backend
types from the ViewFerry source checkout it builds. The default checkout
is the root of this repository. Use `VF_SOURCE` with an absolute path to
build the same probe against an older checkout.

## Build and compare

Run these commands from the repository root using Windows, Ninja and
MinGW-w64. The fresh build directories keep the two source versions
independent. An existing checkout of `105ef7f` can serve as the baseline.

```powershell
git worktree add --detach build/panel-probe-base-src 105ef7f
$base = (Resolve-Path build/panel-probe-base-src).Path

cmake -S toolchain/isolated_ctest -B build/panel-probe-launcher -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ -DBUILD_TESTING=OFF
cmake --build build/panel-probe-launcher --target isolated_ctest

cmake -S toolchain/panel_probe -B build/panel-probe-base -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ "-DVF_SOURCE=$base"
cmake -S toolchain/panel_probe -B build/panel-probe-current -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++
cmake --build build/panel-probe-base --target view_ferry_panel_probe --parallel 4
cmake --build build/panel-probe-current --target view_ferry_panel_probe --parallel 4
```

Alternate the baseline and current build for three runs each. The
[launcher](../isolated_ctest/README.md) opens a private desktop for each
test. CTest prints the four CSV rows into that run's log.

```powershell
$launcher = (Resolve-Path build/panel-probe-launcher/isolated_ctest.exe).Path
$ctest = (Get-Command ctest).Source
foreach ($round in 1..3) {
    foreach ($variant in @('base', 'current')) {
        $out = "build/panel-probe-$variant"
        $log = "$out/round-$round.log"
        & $launcher $log $ctest --test-dir $out -V `
            -R '^panel_probe\.measurement$' --no-tests=error
        if ($LASTEXITCODE -ne 0) {
            Get-Content -LiteralPath $log
            throw "Panel measurement failed in $variant, round $round."
        }
        Select-String -LiteralPath $log -Pattern '^1: (normal|immediate),'
    }
}
```

## Workload and first results

Each case creates eight 380 × 32 child HWNDs. It warms up for five rounds,
then submits 48 rounds of either full damage or a 30 × 12 damage rectangle.
The two modes set the same flag used by normal presentation and the Win32
move and size loop. Timing starts immediately before invalidation and ends
after processing the eight paint messages. The probe reports the nearest-rank
p50 and p95 in milliseconds and counts the Direct2D targets retained by
the panels and the factories used by the case. The current window-owned
factory counts once if it exists. With an older checkout that owns factories
per control, the probe counts the factories retained by the measured panels.
Each case processes 384 measured paints.

The first comparison used Windows 11 build 26300, Intel Core i9-14900HX,
MinGW-w64 GCC 16.2.0, CMake 4.4.2 and Ninja 1.13.2, with a Release C++11
build. Both source trees started at `105ef7f`. The candidate added the Win32
paint DC path for a plain Panel's background. Each table entry is the
median of its three run-level percentiles.

| Mode | Damage | Baseline p50 / p95 (ms) | Candidate p50 / p95 (ms) |
| --- | --- | ---: | ---: |
| Normal | Partial | 0.566 / 3.519 | 0.171 / 0.410 |
| Normal | Full | 0.456 / 4.919 | 0.121 / 0.477 |
| Immediate | Partial | 0.613 / 1.305 | 0.161 / 0.573 |
| Immediate | Full | 0.625 / 1.129 | 0.111 / 0.917 |

The baseline retains eight Direct2D targets and eight factories per case.
The candidate retains zero. Inspect timing trends across runs on the same
machine. The CTest result checks whether the paint workload ran, with zero
timing thresholds. The private desktop does not establish compositor
latency, real input responsiveness, final screen pixels or display FPS.
For clipping, theme and custom draw behavior, see the separate
[`panel.background` test](../../source/panel/test/background.cpp).
