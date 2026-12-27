# 桌面 SDK 验收

[English](../desktop_sdk.md) · **简体中文**

[安装](../../zh/quick_start.md) · [控件能力表](../../zh/controls.md) · [运行展示厅](../../../examples/docs/zh/README.md#控件展示厅) · [打包工具](../../../toolchain/package_sdk/zh/README.md)

两个平台的开发包均基于 [`3ffda66`](https://github.com/CarolDestiny/ViewFerry/commit/3ffda6697b9c28574ebe2fd1f659c7360cf71e38)。
SDK 版本为 `0.1.0`。两份归档都在本机以 Release 配置编译，当前恢复点未创建发布标签。
接入时请用同一套头文件、编译工具链和运行库重新编译应用。

## 可以直接试用的示例

| `bin` 下的程序 | 验收操作 |
| --- | --- |
| `view_ferry_control_gallery_demo` | 切换主题和镜像，把滑块拖出两端，连续点击后台任务按钮，右击图表改成柱状图。 |
| `view_ferry_settings_download_demo` | 选择 **Try 3 samples**，暂停一项后关闭主窗口。未结束的任务转入紧凑窗口。关闭紧凑窗口结束会话。 |
| `view_ferry_text_edit_button_demo` | 输入 `你好世界`，点击两次 **Read field**。标签与两次控制台输出的内容相同。 |
| `view_ferry_remote` | 用[任务站启动器](../../../examples/docs/zh/remote_station.md)生成临时演示凭据，运行主机、两个副本和 Agent。 |

Windows 文件名带 `.exe`。两个本地后端都能原生绘制 18 种控件。[查看器](../../../source/observation_view/docs/zh/README.md)
可重建其中 13 种，按主机计算的坐标还原子树，只允许向主机请求获准的按钮操作。主机可以过滤字段，
副本中的编辑器保持禁用。详见[类型清单与更新流量](remote_station.md#控件类型清单的开销)。

## 自动验证

每格均为单个配置的结果，Debug 和 Release 分别执行。Windows 另建一个静态链接 OpenSSL 的任务站配置。

| 流水线 | 库与集成 | 独立接入程序 | 重新编译的示例 |
| --- | --- | --- | --- |
| [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/52062099265) | 默认 160 项，另有 7 项任务站检查 | 4 | 8 项和 1 项显示工具检查 |
| [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/52062099275) | 启用 X11 和任务站时 116 项，关闭原生窗口时 60 项 | 4 | 9 项，含任务站 |

[绘制检查](https://github.com/CarolDestiny/ViewFerry/actions/runs/52062099234)在 Windows、Linux 和 macOS 分别运行视觉场景与 CPU 参考回归。
原生窗口后端为 Win32 和 Linux X11，macOS 只验证绘制。

本机 `x11-debug` 和 `x11-release` 预设默认不含网络示例，各通过 110 项。打开任务站选项后各通过 116 项。
[展示厅原生交互](../../../examples/gallery_x11_smoke.hpp)在专用 Xvfb 中用 XCB 定向发送事件，并读回图表像素。
[弹层测试](../../../source/main_windows/test/x11_popup_lifetime.cpp)覆盖菜单打开时收到关窗请求、原生窗口销毁、
隐藏主窗及显式析构。[模型测试](../../../source/list_view/test/x11_notifications.cpp)在回调暂停时替换模型，
还会在控件卸载、重新挂载和关窗期间写入模型。

GCC 15.2 配合 AddressSanitizer 和 UndefinedBehaviorSanitizer，在关闭泄漏检测时通过 116 项。
另选 7 项开启泄漏检测，弹层、输入路由和展示厅三个测试进程退出时各报告 Fontconfig 的 3 次分配，
共 320 字节。独立调用字体库初始化也能复现。前期按 1、64、512 批分别测量，未见随批次数增长。
库中没有主动清空进程全局字体缓存。

## 归档核对

每个包都带可选的远程示例、51 个公共头文件和 28 个 ViewFerry 静态库。
[打包工具](../../../toolchain/package_sdk/zh/README.md)读回每个普通文件，逐个比对 SHA-256。
两份归档都解压到包含中文和空格的目录，并从解压目录重建示例。
Windows 的长路径测试使用 Visual Studio 生成器。Linux 的重建示例在 Xvfb 中通过全部 9 项测试。
下表的校验值对应此次本地构建，重新编译可能得到不同的二进制文件。

| 归档 | 文件数 | 字节数 | SHA-256 |
| --- | ---: | ---: | --- |
| `ViewFerry-0.1.0-windows-x64-msvc-3ffda66.zip` | 162 | 6,179,877 | `3e9ad17da8ed5fced7b4886d4854548dc8a92fd906d5fb2e98820ccc7ef843ee` |
| `ViewFerry-0.1.0-linux-x86_64-x11-3ffda66.tar.gz` | 134 | 2,086,356 | `d292ae2cf581a32e73838f164907a490ff6daf331d93357d9c855c3b02d267e7` |

Windows 使用 MSVC 19.51 x64 和动态 CRT，任务站静态链接 OpenSSL 3.6.3。
本机还用 GCC 16.2 编译了 Windows 默认测试、重建示例和 C++11/17 接入程序。
本次提交的 Windows 原生交互测试在 CI 执行。此前在私有桌面遇到过[像素读回限制](windows_sdk.md#后台窗口与私有桌面诊断)
和[菜单高亮偶发超时](remote_station.md#解压接入和输入测试)。私有桌面的原生菜单测试仍可能触发系统提示音，重复验证请使用独立执行机。

Linux 包在 WSL 2 的 Ubuntu 26.04 上用 GCC 15.2 和 C++11 构建，运行需要相应的 XCB、
Cairo、Pango 和 C++ 运行库。任务站还使用 `libssl.so.3`、`libcrypto.so.3`，程序引用了
`GLIBCXX_3.4.32`。较早的发行版建议从源码构建。X11 原生输入法组合、剪贴板大块增量传输和原生
Wayland 不在[当前支持范围](../../../source/main_windows/docs/zh/linux_x11.md#支持范围)内。

## 发布前的实机检查

- 使用 [Windows 显示检查工具](../../../toolchain/display_check/zh/README.md)，记录真实鼠标捕获、
  实时拉伸、帧间隔与不同缩放屏幕之间的切换。本机两块屏幕均报告 120 DPI。
  软件定向消息和 Xvfb 无法验证实际屏幕呈现。
- 在[两台物理设备](../../../examples/docs/zh/remote_station.md#在不同机器之间使用)上运行任务站。
  分别记录本地操作、获准的远程操作、撤权后遭拒、断线续传和观察者退出后主机继续工作。
  开发期间在同一台电脑的 Windows 和 WSL 上互换过主机与客户端角色，尚未测量两台物理设备间的网络延迟和丢包。
