# ViewFerry

[English](../../README.md) · **简体中文**

一个面向本地与远程交互的 C++ GUI 库。应用掌握自己的主线程，窗口可以随时打开、独立运行和关闭。

假设一个计算任务已经在跑。工作线程打开监控窗口，更新进度和状态。用户关闭监控窗口，计算照常继续。目前可授权本机另一个进程或脚本 Agent 查询状态、点击按钮。跨机器访问仍在规划中。

**当前进度**　已支持 Win32 顶级窗口和自定义子窗口、Direct2D 呈现器、布局约束、[本机跨进程只读同步](../protocol/zh/observation_read_only.md)、[可编辑模型](../../source/model/docs/zh/README.md)、[值和项目绑定](../../source/binding/docs/zh/README.md)及 [18 种内置控件](controls.md)。可运行[控件展示厅](../../examples/docs/zh/README.md)和[模拟下载管理器](../../examples/docs/zh/settings_download_demo.md)。任务队列可以跨窗口持续运行。安装发布、只读同步与[主机授权交互](../protocol/zh/observation_interaction.md)的进度见[执行计划](../plans/zh/control_library_execution.md)。

**Windows 开发版 SDK 0.1.0**　[自定义模型](../../source/model/docs/zh/README.md#自定义模型订阅)可直接使用应用自己的数据。右击[展示厅](../../examples/docs/zh/README.md#控件展示厅)底部的示例图表，试用[上下文菜单](../../source/menu/docs/zh/context_menu.md)和 [Direct2D 原生自绘](../../source/control/docs/zh/d2d1_control.md)。

**Linux X11**　[第二后端](../../source/main_windows/docs/zh/linux_x11.md)和 Windows 运行同一份[任务计数器](../../examples/button_demo.cpp)。目前支持 Button、Label、CheckBox、ProgressBar、自绘 Control 和只读查看器。完整控件展示厅和下载管理器仍需 Windows。

[高概念 · 最终使用体验](vision.md) · [开发规范](CONTRIBUTING.md) · [代码规范](coding_standards.md) · [设计稿](design.md) · [阶段计划](plan.md)

## 第一版要保留的体验

- **应用掌握主线程。** 任意业务线程都能创建顶级窗口。每个顶级窗口有独立的 UI 线程和消息循环。
- **直接操作 C++ 对象。** 可以把窗口和控件写成普通成员，通过继承定制控件。调用者不用手动切换线程。
- **自己掌握控件行为。** 控件自行处理交互，通过平台无关的绘制接口定制外观。
- **窗口可以单独退出。** 调用者选择何时等待窗口结束，窗口退出不接管应用的退出流程。

## 快速入门

按[快速入门](quick_start.md)安装 ViewFerry。Windows 还可运行 Gallery，编译一个可点击的按钮。已有 `app` 目标的项目可以按需链接模块。

```cmake
find_package(ViewFerry CONFIG REQUIRED)
target_link_libraries(app PRIVATE ViewFerry::main_windows ViewFerry::button)
```

将 `view_ferry_read_only_demo.exe` 与 `view_ferry_read_only_viewer.exe` 放在同一目录，运行前者。主机模拟传输，查看端重建共享控件，对未知控件显示占位，私有标签只留在主机。添加 `--smoke` 可以[测量实际传输字节](../measurements/zh/r7_read_only.md)。

运行 `view_ferry_interaction_demo.exe` 体验[主机授权点击](../../examples/docs/zh/README.md)。依次在主机和控制端记录审批，再在主机点击 **Run Agent**。三次操作进入同一份业务回调，独立的查看端显示结果并禁用输入。

## 源码模块

代码按功能放在 [source/](../../source/)。[模块索引](../../source/zh/README.md)记录依赖方向。[error](../../source/error/docs/zh/README.md) 定义共享错误码，[drawing](../../source/drawing/docs/zh/README.md) 定义绘制接口与一致性要求，[layout](../../source/layout/docs/zh/README.md) 定义与平台无关的几何约束，[control](../../source/control/docs/zh/README.md) 定义控件基类，[model](../../source/model/docs/zh/README.md) 定义可编辑值和项目模型，[button](../../source/button/docs/zh/README.md) 提供语义点击控件，[text_edit](../../source/text_edit/docs/zh/README.md) 提供逻辑 UTF-8 文本值，[progress_bar](../../source/progress_bar/docs/zh/README.md) 提供有范围的进度展示，[observation](../../source/observation/docs/zh/README.md) 提供过滤后的状态与本机管道，[observation_view](../../source/observation_view/docs/zh/README.md) 重建只读控件，[main_windows](../../source/main_windows/docs/zh/README.md) 定义顶级窗口接口。使用者通过以下路径包含它们。

```cpp
#include <view_ferry/button.hpp>
#include <view_ferry/binding.hpp>
#include <view_ferry/control_binding.hpp>
#include <view_ferry/control.hpp>
#include <view_ferry/drawing.hpp>
#include <view_ferry/error.hpp>
#include <view_ferry/layout.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/model.hpp>
#include <view_ferry/progress_bar.hpp>
```

接入已有项目和新增模块的步骤见[开发规范](CONTRIBUTING.md)。[示例](../../examples/docs/zh/README.md)中包含模拟下载窗口和控件展示厅。要在 Windows 上运行[工具链检查](../../toolchain/)，从仓库根目录执行以下三条命令。

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

默认的 `linux-debug` 和 `linux-release` 预设仍用于测试可移植模块和未启用窗口后端时的错误码。需要原生窗口时，[安装 X11 依赖](../../source/main_windows/docs/zh/linux_x11.md)，使用独立目录构建。

```bash
cmake -S . -B build/x11 -G Ninja -DVIEW_FERRY_X11=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/x11 --target view_ferry_button_demo
./build/x11/view_ferry_button_demo
```

[阶段计划](plan.md)记录已验收的里程碑和后续可独立推进的方向。

[设计稿](design.md)记录线程、控件寿命、远程同步和 Agent 如何衔接，也标出哪些做法还可以换。

## 长期目标

主机运行应用逻辑，其他客户端同步窗口状态并在本地绘制。只读客户端可以观看，获准操作的客户端和 Agent 把意图交给主机处理。以低带宽和低内存占用为优化目标，保留可复测的数据。

第一站是 Windows。后续考虑其他平台和从 XAML 一类描述文件生成 C++ 的工具，手写 C++ 始终保留。

## 开源许可

ViewFerry 由 [CarolDestiny](https://github.com/CarolDestiny) 发起，采用 [Apache License 2.0](../../LICENSE) 开源。版权与署名信息见 [NOTICE](../../NOTICE)。
