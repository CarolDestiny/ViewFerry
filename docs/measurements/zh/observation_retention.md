# Windows 观察历史保留测量

[English](../observation_retention.md) · **简体中文**

本次测量接续 [Windows 发布审查](windows_release_review.md)，记录隐藏窗口保留每条修订所需的内存。
环境为 Windows 11 build 26300，使用迁移后的 `f66f870` Release SDK，由 MSVC 19.51 x64 构建。
[探针](../../../toolchain/history_probe/main.cpp)通过 `find_package(ViewFerry CONFIG REQUIRED)`
独立构建，仅使用公开头文件。

## 工作负载与校验

每种模式从独立进程启动，在同一个 `MainWindows` 对象上两次创建、关闭并销毁隐藏窗口。
每扇窗口挂载一个 `ProgressBar`，以每秒约 10,000 次的速率循环写入 0 至 100，共写入 200,000 次。
写完后空闲五秒，再进行最后一次读回。

| 模式 | 写入期间的读取操作 |
| --- | --- |
| 未读 | 写入前通过 `observation_snapshot()` 取得基线。写入期间不请求历史。 |
| 轮询 | 通过 `observation_subscribe()` 取得基线。每次写满 1,000 条后读回，校验通过再推进游标。 |

空闲结束后，两种模式都从原游标读回全部 200,000 条变化。探针核对窗口、控件、连续修订号、
属性名和属性值，以及最终快照修订号。重开窗口时，检查窗口标识已更新、附加控件后的修订计数恢复到起点。
CTest 串行运行两种模式，每个进程限时 180 秒。任一采样点的私有提交内存超过 256 MiB 时，探针失败。

## 结果

2026-12-26，两项测试通过，共耗时 100.28 秒。四扇窗口的最终读回共校验 800,000 条变化。每扇窗口写完时修订号均为
200,010，其中前 10 条来自控件挂载。轮询各批次也分别通过了 1,000 条连续变化的校验。

下表记录各进程首轮开窗的私有提交内存。

| 写入数 | 约耗时 | 未读（MiB） | 轮询（MiB） |
| ---: | ---: | ---: | ---: |
| 0，挂载后 | 0 秒 | 1.30 | 1.31 |
| 25,000 | 2.5 秒 | 7.59 | 8.07 |
| 50,000 | 5 秒 | 13.07 | 13.55 |
| 75,000 | 7.5 秒 | 18.00 | 18.48 |
| 100,000 | 10 秒 | 25.40 | 25.89 |
| 125,000 | 12.5 秒 | 25.40 | 25.89 |
| 150,000 | 15 秒 | 36.50 | 36.98 |
| 175,000 | 17.5 秒 | 36.50 | 36.98 |
| 200,000 | 20 秒 | 36.50 | 36.98 |
| 200,000，空闲后 | 25 秒 | 36.50 | 36.98 |

台阶式增长符合宿主历史容器扩容的特征。一次性读回时，调用方持有的副本让私有提交内存增加约 32.1 MiB。
该 SDK 中每个 `ObservationChange` 占 168 字节。释放副本后，内存回到写入结束时的水平。
`close()` 和 `wait_closed()` 返回后仍保留大部分内存。`destruct()` 释放运行时及其占用的大部分内存。
重开后，两种模式再次呈现相同的变化趋势。

| 模式与轮次 | 空闲后（MiB） | 持有完整副本（MiB） | 关闭后（MiB） | 销毁后（MiB） |
| --- | ---: | ---: | ---: | ---: |
| 未读，首轮 | 36.50 | 68.61 | 34.60 | 1.27 |
| 未读，重开 | 36.40 | 68.51 | 36.40 | 3.07 |
| 轮询，首轮 | 36.98 | 69.09 | 34.61 | 1.27 |
| 轮询，重开 | 36.88 | 68.99 | 34.51 | 1.18 |

持续读取和停止写入五秒后，历史仍可完整读回，符合[观察历史保留约定](../../../source/observation/docs/zh/README.md#模型)。
长期运行的窗口会随修订累积占用更多内存。从很早的游标请求全量增量时，调用方会额外持有一份副本。
本次只测量了单个控件的短数字值、四轮约 25 秒的窗口生命周期和本地调用。
长文本、多窗口同时运行、画面呈现和传输缓冲区仍待测量。采样之间可能出现更高的瞬时提交量。

## 复现

在 MSVC 开发者终端中进入仓库根目录。要复测基准版本，将 `$sdkSource` 指向单独检出的 `f66f870`。
已有 SDK 时，将 `$sdk` 指向安装目录，跳过 SDK 的配置、构建和安装三条命令。
探针在开窗前检查所在桌面，发现处于系统输入桌面时会退出。[启动器用法](../../../toolchain/isolated_ctest/zh/README.md)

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

输出包含耗时毫秒数、写入数、修订号、私有提交字节数和工作集字节数。私有提交字节数取自 `GetProcessMemoryInfo`
的 `PrivateUsage`，统计整个进程，包含分配器和 Windows 运行时开销。表中内存数据以 MiB 为单位，1 MiB 等于 1,048,576 字节。
仓库启动器后来在 MSVC 19.51 和 MinGW GCC 16.2 下均通过冒烟测试。使用 MSVC 构建的启动器重跑轮询用例，
历时 50.11 秒，两轮历史均通过校验。
