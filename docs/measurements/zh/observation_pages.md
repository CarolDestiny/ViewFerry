# Windows 观察历史读回测量

[English](../observation_pages.md) · **简体中文**

本次测量接续[历史保留测量](observation_retention.md)。
[独立探针](../../../toolchain/history_probe/main.cpp)链接已安装的 Windows Release SDK，
对比通过 `observation_changes()` 和 `observation_page()` 读回相同的 200,000 条修订。

## 工作负载与测量方法

每次测量都从独立进程启动，创建一扇挂载了 `ProgressBar` 的隐藏窗口。
进度值在 0 至 100 之间循环，共提交 200,000 次变化，全部写完后开始读回。
两种模式使用相同起点和写入序列。

| 模式 | 读取方式 |
| --- | --- |
| 全量 | 单次调用读回全部 200,000 条变化，同一个向量持有完整结果。 |
| 分页 | 每次最多读回 1,000 条变化。用首批返回的 `through` 固定终点，每次续读同时传入上一批的游标。校验并释放本页后再读下一页。 |

探针核对窗口和控件标识，逐条检查修订号、属性名和属性值。
分页模式还校验每批的续读游标和 `has_more()`。两种模式均与窗口最终快照的修订号核对。

私有提交内存取自 `GetProcessMemoryInfo` 的 `PrivateUsage`。
采样点包括开始读取前、每批结果仍被调用方持有时，以及释放结果后。
读回内存增量为持有结果时的最高采样值减去读取前的采样值。
结果向量容量和进程内存分别记录。

API 耗时为读回调用的累计墙钟时间，包含同步派发到窗口线程的等待。
另记录耗时最长的一次调用。完整读回耗时还包含逐条校验、释放结果和内存采样。

## 结果

2026-12-26，两种模式各独立运行三次，全部通过。环境为 Windows 11 build 26300，使用
MSVC 19.51 x64 Release SDK。每轮均核对修订 11 至 200,010。1 MiB 为 1,048,576 字节。

| 每轮指标 | 全量 | 分页 |
| --- | ---: | ---: |
| API 调用次数 | 1 | 200 |
| 单次最大返回条数和向量容量 | 200,000 | 1,000 |
| 最大容量下记录占用字节数 | 33,600,000 | 168,000 |
| 持有结果时的私有提交内存增量 | 32.113 MiB | 采样增量 0 MiB |
| API 累计耗时，中位数（范围） | 7.503 ms（7.112–10.124） | 8.020 ms（6.956–12.731） |
| 最长单次调用，中位数（范围） | 7.503 ms（7.112–10.124） | 0.167 ms（0.149–0.246） |
| 读回加校验和采样，中位数（范围） | 18.100 ms（16.986–20.925） | 16.695 ms（14.195–20.735） |

六轮开始读取前的私有提交内存为 36.383–36.750 MiB。全量读回每轮均增加 33,673,216 字节。
分页三轮中，持有页面时的最高采样值都与读前一致。单页仍持有 168,000 字节的记录缓冲区，
这部分可使用进程已提交的内存。分页减少了同时持有的记录，并缩短单次调用，两种模式读完整份历史的耗时区间重叠。

两种模式都在宿主中保留完整历史。本次只测量了短数值、停止写入后的本地读取和调用边界的进程内存采样。
长文本、传输和并发写入属于不同的工作负载。

六轮原始数据位于 `build/pages-history/reads.log`。旧的两种模式在 `f66f870` SDK 上复跑通过，
输出见 `build/pages-history/legacy.log`。

## 复现

在 MSVC 开发者终端中进入仓库根目录，通过[独立桌面启动器](../../../toolchain/isolated_ctest/zh/README.md)运行。
已有支持分页的 Release SDK 时，将 `$sdk` 指向安装目录，跳过 SDK 构建和安装步骤。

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

`VIEW_FERRY_HISTORY_PAGE_PROBE` 默认为关闭，使用旧 SDK 时仍能构建原来的
`unread` 和 `polling` 模式。
