# Win32 Panel 绘制基准

[English](../README.md) · **简体中文** · [首轮 A/B 原始数据](../measurements.csv)

这个独立程序测量普通 [Panel](../../../source/panel/docs/zh/README.md) 的绘制提交耗时。
它使用所构建 ViewFerry 源码中的私有后端类型。默认使用本仓库根目录，也可以通过
`VF_SOURCE` 指定旧版源码的绝对路径，用同一个探针进行对比。

## 构建与对比

在 Windows 上使用 Ninja 和 MinGW-w64，从仓库根目录运行。两个构建目录分别使用
各自的源码。已有 `105ef7f` 的源码副本时，可直接用作基线。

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

基线和当前版交替运行，各测三次。[启动器](../../isolated_ctest/zh/README.md)为每次测试
创建独立桌面。CTest 会把四组 CSV 数据写入本次日志。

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
            throw "Panel 基准失败，版本 $variant，轮次 $round。"
        }
        Select-String -LiteralPath $log -Pattern '^1: (normal|immediate),'
    }
}
```

## 负载与首轮结果

每组创建八个 380 × 32 的子 HWND，先预热五轮，再记录 48 轮。脏区覆盖整个客户区
或一个 30 × 12 的矩形。两种模式分别设置普通呈现和 Win32 移动、缩放循环所用的标志。
计时从请求失效前开始，到处理完八个控件的绘制消息结束。每组计入 384 次绘制，
记录以毫秒计的最近秩法 p50、p95，同时统计 Panel 的 Direct2D 绘制目标
以及本组使用的工厂。当前版本按顶级窗口统计，共享工厂存在时只计一次。
若使用工厂仍归各控件所有的早期源码，则统计参与测量的 Panel 所保留的工厂。

首轮在 Windows 11 build 26300、Intel Core i9-14900HX、MinGW-w64 GCC 16.2.0、
CMake 4.4.2 和 Ninja 1.13.2 上测试，使用 Release C++11。两份源码均以
`105ef7f` 为起点，候选版为普通 Panel 增加了使用 Win32 绘制 DC 的背景路径。
表中每项为三次运行对应分位数的中位数。

| 呈现模式 | 脏区 | 基线 p50 / p95（ms） | 候选版 p50 / p95（ms） |
| --- | --- | ---: | ---: |
| 普通 | 局部 | 0.566 / 3.519 | 0.171 / 0.410 |
| 普通 | 整个客户区 | 0.456 / 4.919 | 0.121 / 0.477 |
| 即时 | 局部 | 0.613 / 1.305 | 0.161 / 0.573 |
| 即时 | 整个客户区 | 0.625 / 1.129 | 0.111 / 0.917 |

每组中，基线保留八个 Direct2D 绘制目标和八个工厂，候选版均为零。
在同一台机器上比较多轮耗时趋势。CTest 只验证绘制负载能否完成，耗时没有通过阈值。
独立桌面结果无法说明桌面合成延迟、实际输入响应、最终屏幕像素或显示帧率。
裁剪、主题和自绘行为由单独的 [`panel.background` 测试](../../../source/panel/test/background.cpp)覆盖。
