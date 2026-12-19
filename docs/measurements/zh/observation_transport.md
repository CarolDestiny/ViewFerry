<!-- SPDX-License-Identifier: Apache-2.0 -->

# 观察传输时间测量夹具

[English](../observation_transport.md) · **简体中文**

这个夹具测量当前进程内的观察发布者和交付接口。它分别记录五种情况，未来替换为 socket
或管道 sink 时，不会把连接建立和稳定状态工作混在一起。

五种情况是初次快照连接、已经 live 连接上的 1,000 次空闲调用、一次属性编辑、32 次顺序
进度更新，以及为最新保留变化执行重连。除空闲情况外，每项都包含主机准备、批次校验、
连接建立和队列交付。空闲情况只测量已经 live 连接上的重复 `send_next()`。

程序位于
[`source/observation/test/transport_measurements.cpp`](../../../source/observation/test/transport_measurements.cpp)，
注册名是 `observation.transport_measurements`。它输出微秒耗时，不设置性能阈值。数值只是
当前环境样本，不代表网络吞吐或延迟。

构建 preset 后可以直接运行。

```powershell
& .\build\debug\source\observation\vf_observation_transport_measurements_test.exe
```

夹具或构建机器变化时应重新记录测量结果。当前记录保留为控制台输出，方便未来传输实现
使用相同的五个标签报告。

当前夹具在 Windows Debug 下的一次样本如下。

| 情况 | 耗时微秒 | 帧数 |
| --- | ---: | ---: |
| 初次连接 | 13 | 1 |
| 1,000 次空闲调用 | 5 | 不适用 |
| 单行编辑 | 4 | 1 |
| 32 次进度更新 | 131 | 不适用 |
| 重连 | 2 | 1 |

这些数值只来自一次本地运行，不应作为性能结论。
