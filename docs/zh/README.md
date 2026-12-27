# ViewFerry

[English](../../README.md) · **简体中文**

**一个让应用保留主线程的 C++11 GUI 库。** 每个顶级窗口独立运行 UI 线程。
可以在工作线程创建窗口，从应用线程直接操作控件，关闭窗口后程序继续运行。

[从一个按钮开始](quick_start.md) · [查看 18 种控件](controls.md) · [运行任务站](../../examples/docs/zh/remote_station.md) · [SDK 验收](../measurements/zh/desktop_sdk.md) · [开发进度](work_state.md)

![任务站、只读查看端和获准操作的控制端](../media/task_station.png)

这三个窗口共享同一份任务状态，只有主机执行业务回调。
可选的[远程示例](../../examples/docs/zh/remote_station.md)使用双向认证的 TLS 连接。
主机发送过滤后的字段，每次操作只更新一个图表采样点。客户端在本地绘制，
Agent 也能查询相同状态并请求获准的点击。普通本地应用无需 OpenSSL，也不打开监听端口。

**Windows** 使用 Win32 子窗口、Direct2D 和 DirectWrite。可以直接试用
[控件展示厅](../../examples/docs/zh/README.md#控件展示厅)、[模拟下载管理器](../../examples/docs/zh/settings_download_demo.md)
和[显示检查](../../toolchain/display_check/zh/README.md)。按需使用[约束布局](../../source/layout/docs/zh/README.md)、
[可编辑模型](../../source/model/docs/zh/README.md)和[绑定](../../source/binding/docs/zh/README.md)。

**开发版 SDK 0.1.0**　[自定义模型](../../source/model/docs/zh/README.md#自定义模型订阅)可直接使用应用自己的数据。右击[展示厅](../../examples/docs/zh/README.md#控件展示厅)底部的示例图表，试用[上下文菜单](../../source/menu/docs/zh/context_menu.md)和 [Direct2D 原生自绘](../../source/control/docs/zh/d2d1_control.md)。

**Linux X11** 和 Windows 运行同一份[展示厅](../../examples/docs/zh/README.md#控件展示厅)和[模拟下载管理器](../../examples/docs/zh/settings_download_demo.md)。
[X11 后端](../../source/main_windows/docs/zh/linux_x11.md)用 Cairo 和 Pango 绘制全部 18 种控件。
直接自绘可以继承 [CairoControl](../../source/control/docs/zh/cairo_control.md)。命名管道示例仍使用 Windows。

| [控件展示厅](../../examples/control_gallery_demo.cpp) | [模拟下载管理器](../../examples/settings_download_demo.cpp) |
| --- | --- |
| ![运行后台任务时的深色展示厅与 Cairo 柱状图](../media/gallery_x11.png) | ![三个模拟任务，两个运行、一个排队](../media/downloads_x11.png) |

[高概念 · 最终使用体验](vision.md) · [开发规范](CONTRIBUTING.md) · [代码规范](coding_standards.md) · [设计稿](design.md) · [阶段计划](plan.md)

## 第一版要保留的体验

- **应用掌握主线程。** 任意业务线程都能创建顶级窗口。每个顶级窗口有独立的 UI 线程和消息循环。
- **直接操作 C++ 对象。** 可以把窗口和控件写成普通成员，通过继承定制控件。调用者不用手动切换线程。
- **自己掌握控件行为。** 控件自行处理交互，通过平台无关的绘制接口定制外观。
- **窗口可以单独退出。** 调用者选择何时等待窗口结束，窗口退出不接管应用的退出流程。

## 快速入门

按[快速入门](quick_start.md)安装 ViewFerry。Windows 和 Linux X11 都可以运行展示厅并编译一个可点击的按钮。已有 `app` 目标的项目可以按需链接模块。

```cmake
find_package(ViewFerry CONFIG REQUIRED)
target_link_libraries(app PRIVATE ViewFerry::main_windows ViewFerry::button)
```

将 `view_ferry_read_only_demo.exe` 与 `view_ferry_read_only_viewer.exe` 放在同一目录，运行前者。主机模拟传输，查看端重建共享控件，对未知控件显示占位，私有标签只留在主机。添加 `--smoke` 可以[测量实际传输字节](../measurements/zh/r7_read_only.md)。

运行 `view_ferry_interaction_demo.exe` 体验[主机授权点击](../../examples/docs/zh/README.md)。依次在主机和控制端记录审批，再在主机点击 **Run Agent**。三次操作进入同一份业务回调，独立的查看端显示结果并禁用输入。

## 源码模块

代码按功能放在 [source/](../../source/)。[模块索引](../../source/zh/README.md)记录依赖方向。[error](../../source/error/docs/zh/README.md) 定义共享错误码，[drawing](../../source/drawing/docs/zh/README.md) 定义绘制接口与一致性要求，[layout](../../source/layout/docs/zh/README.md) 定义与平台无关的几何约束，[control](../../source/control/docs/zh/README.md) 定义控件基类，[model](../../source/model/docs/zh/README.md) 定义可编辑值和项目模型，[button](../../source/button/docs/zh/README.md) 提供语义点击控件，[text_edit](../../source/text_edit/docs/zh/README.md) 提供逻辑 UTF-8 文本值，[progress_bar](../../source/progress_bar/docs/zh/README.md) 提供有范围的进度展示，[observation](../../source/observation/docs/zh/README.md) 提供过滤后的状态与本机管道，[observation_view](../../source/observation_view/docs/zh/README.md) 重建查看窗口，[remote](../../source/remote/docs/zh/README.md) 传输有上限的状态页，[main_windows](../../source/main_windows/docs/zh/README.md) 定义顶级窗口接口。使用者通过以下路径包含它们。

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
cmake --preset x11-release
cmake --build --preset x11-release --target view_ferry_control_gallery_demo
./build/x11-release/view_ferry_control_gallery_demo
```

[阶段计划](plan.md)记录已验收的里程碑和后续可独立推进的方向。

[设计稿](design.md)记录线程、控件寿命、远程同步和 Agent 如何衔接，也标出哪些做法还可以换。

## 长期目标

主机运行应用逻辑，其他客户端同步窗口状态并在本地绘制。只读客户端可以观看，获准操作的客户端和 Agent 把意图交给主机处理。以低带宽和低内存占用为优化目标，保留可复测的数据。

原生窗口后端目前覆盖 Windows 和 Linux X11。后续可扩展到其他平台，也可以从 XAML 一类描述文件生成 C++，手写 C++ 始终保留。

## 开源许可

ViewFerry 由 [CarolDestiny](https://github.com/CarolDestiny) 发起，采用 [Apache License 2.0](../../LICENSE) 开源。版权与署名信息见 [NOTICE](../../NOTICE)。
