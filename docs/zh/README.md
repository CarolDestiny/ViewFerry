# ViewFerry

[English](../../README.md) · **简体中文**

一个面向本地与远程交互的 C++ GUI 库。应用掌握自己的主线程，窗口可以随时打开、独立运行和关闭。

假设一个计算任务已经在跑。工作线程打开监控窗口，更新进度和状态。用户关闭监控窗口，计算照常继续。以后，同一扇窗口还能在另一台机器上查看和操作，或让获得授权的 Agent 查询状态、触发动作。

**当前进度**　已有控件基类、带逐像素黄金测试的确定性整数光栅器，以及 Win32 子窗口呈现路径。绘制核心不依赖平台；跨平台 CI 矩阵正在建立。以下其他能力仍是设计目标。

[高概念 · 最终使用体验](vision.md) · [开发规范](CONTRIBUTING.md) · [代码规范](coding_standards.md) · [设计稿](design.md) · [阶段计划](plan.md)

## 第一版要保留的体验

- **应用掌握主线程。** 任意业务线程都能创建顶级窗口。每个顶级窗口有独立的 UI 线程和消息循环。
- **直接操作 C++ 对象。** 可以把窗口和控件写成普通成员，通过继承定制控件。调用者不用手动切换线程。
- **自己掌握控件行为。** 首个后端用 Win32 子窗口接收输入，控件自行处理交互，并使用共享的确定性像素接口绘制；平台代码只负责呈现像素缓冲区。
- **窗口可以单独退出。** 调用者选择何时等待窗口结束，窗口退出不接管应用的退出流程。

## 从哪里开工

代码按功能放在 [source/](../../source/)。[error](../../source/error/docs/zh/README.md) 定义共享错误码，[control](../../source/control/docs/zh/README.md) 定义所有控件的基类，[main_windows](../../source/main_windows/docs/zh/README.md) 集中声明顶级窗口的公开接口。使用者通过以下路径包含它们。

```cpp
#include <view_ferry/control.hpp>
#include <view_ferry/error.hpp>
#include <view_ferry/main_windows.hpp>
```

接入已有项目和新增模块的步骤见[开发规范](CONTRIBUTING.md)。要在 Windows 上运行[工具链检查](../../toolchain/)，从仓库根目录执行以下三条命令。

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

接下来进入[阶段计划](plan.md)里的第一阶段。第一次演示要验证工作线程打开的两个窗口能各自响应、各自关闭，同时原程序继续工作。

[设计稿](design.md)记录线程、控件寿命、远程同步和 Agent 如何衔接，也标出哪些做法还可以换。

## 长期目标

主机运行应用逻辑，其他客户端同步窗口状态并在本地绘制。只读客户端可以观看，获准操作的客户端和 Agent 把意图交给主机处理。以低带宽和低内存占用为优化目标，保留可复测的数据。

第一站是 Windows。后续考虑其他平台和从 XAML 一类描述文件生成 C++ 的工具，手写 C++ 始终保留。

## 开源许可

ViewFerry 由 [CarolDestiny](https://github.com/CarolDestiny) 发起，采用 [Apache License 2.0](../../LICENSE) 开源。版权与署名信息见 [NOTICE](../../NOTICE)。
