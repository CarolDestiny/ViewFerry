# Linux X11 后端

[English](../linux_x11.md) · **简体中文** · [MainWindows API](README.md)

Windows 和 Linux 使用同一份 C++11 [任务计数器源码](../../../../examples/button_demo.cpp)。
Linux 上每个顶级窗口都有自己的 XCB 连接和 UI 线程。X11 后端需要显式启用，
这样服务器和可移植模块的测试环境可以继续在没有 X11 开发包的机器上构建。

## 运行示例

在 Ubuntu 的仓库根目录运行以下命令。只有隔离测试需要 Xvfb 和 xauth。
像素回读使用 24 位虚拟显示。`-noreset` 让最后一个客户端断开后 X 服务器继续运行，
避免快速关窗再开窗时遇到显示服务重置。

```bash
sudo apt-get install build-essential cmake ninja-build pkg-config libxcb1-dev \
  libxcb-keysyms1-dev libcairo2-dev libpango1.0-dev fonts-dejavu-core xvfb xauth
cmake -S . -B build/x11 -G Ninja -DVIEW_FERRY_X11=ON \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=11 -DCMAKE_CXX_EXTENSIONS=OFF
cmake --build build/x11
xvfb-run -a -s "-screen 0 1280x960x24 -nolisten tcp -noreset" \
  ctest --test-dir build/x11 --output-on-failure --no-tests=error
```

桌面已连接 X 显示服务时，运行 `./build/x11/view_ferry_button_demo`。
点击 **Mark task complete**，拉宽窗口，在按钮新增的区域再点一次。
计数应由 0 变为 1，再变为 2。按钮获得焦点后也可以按空格或回车。关闭窗口后示例退出。
`--smoke` 在隐藏窗口中发起一次经过授权的语义点击，验证观察到的文字、布局和关闭流程。它同样需要显示服务。

## 顶层行为与平台差异

| 行为 | Windows | Linux X11 |
| --- | --- | --- |
| 线程归属 | 每个窗口有独立线程和 Win32 消息循环 | 每个窗口有独立线程，同时等待 XCB 事件和 `eventfd` 唤醒的命令队列 |
| 同步调用 | 每个 UI 线程通过专用的仅消息窗口派发 | 工作线程等待命令返回，同一 UI 线程的回调直接执行 |
| 控件树 | 每个控件一个子 HWND | 顶级窗口共用一个绘制目标，绘制和命中测试使用相同的祖先裁剪范围 |
| 默认绘制 | Direct2D 和 DirectWrite | [18 种内置控件](../../../../docs/zh/controls.md)直接使用 Cairo 和 Pango。背景与可见控件合成一帧后一起呈现 |
| 自定义绘制 | 公共 `on_draw` 或 Windows 绘制扩展 | `Control::on_draw` 使用可移植绘图表面。[CairoControl](../../../control/docs/zh/cairo_control.md) 直接绘制到当前帧。内置控件使用各自的原生绘制器 |
| 焦点与输入 | 原生子窗口焦点与鼠标捕获 | 窗内逻辑焦点、越界拖动、滚轮路由、上下文菜单、键盘导航和文字输入。隐藏、禁用或卸载控件子树会取消相关输入 |
| 几何 | 窗口外框屏幕位置与客户区尺寸 | 客户区原点相对根窗口的位置。窗口管理器可调整位置或大小。坐标为有符号 16 位整数，宽高分别可请求 1 至 32767 |
| 关闭 | `WM_CLOSE` 或 `close()` | `WM_DELETE_WINDOW`、绘制目标被销毁、X 连接中断或 `close()` |

`construct()` 等待原生资源就绪。找不到显示服务时返回 `WINDOW_CREATION_FAILED`，
对象保持 `EMPTY`，可以重试。两个后端都拒绝从另一个窗口的 UI 线程发起同步调用。
借用的控件必须存活到卸载完成。窗口关闭时卸载控件，继续保留观察历史。
用 `wait_closed()` 等待这一过程完成，再从 UI 线程之外调用 `destruct()` 停止并回收线程。
Linux 先结束 Cairo 设备再断开 XCB 连接，同一对象可以再次构造窗口。

## 支持范围

- 两个后端共用布局约束、主题、控件身份、修订历史、[过滤发布](../../../../docs/protocol/zh/observation_read_only.md)
  和[主机授权的按钮点击](../../../../docs/protocol/zh/observation_interaction.md)。
  [`ObservationView`](../../../observation_view/docs/zh/README.md) 在两端都能重建 13 种内置控件。
  自定义数据需要注册绘制器。查看器内置的类型少于本地控件集。
- [展示厅](../../../../examples/docs/zh/README.md#控件展示厅)、[模拟下载管理器](../../../../examples/docs/zh/settings_download_demo.md)
  和[读取输入框](../../../../examples/text_edit_button_demo.cpp)可直接在 X11 运行。
  设置 `VIEW_FERRY_BUILD_REMOTE_DEMO=ON` 可以构建[任务站](../../../../examples/docs/zh/remote_station.md)。
  本机命名管道示例继续使用 Windows。
- XCB 按键输入支持 Shift、拉丁字母大小写锁定、Latin-1、Unicode 键符号和编辑快捷键。
  复杂键盘布局、原生输入法组合和原生 Wayland 后端仍待实现。
- 复制和粘贴使用 X11 的 `CLIPBOARD`。直接传输的文本限 1 MiB，且必须能通过一次服务端请求发送。
  所有者提供 UTF-8，粘贴时接收 `UTF8_STRING`、`text/plain;charset=utf-8` 和传统的 `STRING`。
  等待外部所有者回复的上限为 350 毫秒。暂不支持分块传输，也不负责在所有者退出后保存内容。
- 单层弹出菜单在客户区内显示。菜单打开时仍可分发后台模型更新。
  关窗时先让菜单回调返回，再释放定位控件。
- Linux 保留 `-DVIEW_FERRY_X11=OFF` 的可移植构建。这种配置下无论 `DISPLAY` 如何设置，
  `MainWindows::construct()` 都返回 `WINDOW_CREATION_FAILED`。建议两种配置使用不同构建目录。

## 安装与验收

[快速入门](../../../../docs/zh/quick_start.md)包含安装和从安装目录独立构建示例的命令。
安装后的 CMake 包会通过 pkg-config 查找 XCB、Cairo 和 Pango，只有 Cairo 平台扩展需要对应的原生类型，由导出的目标提供头文件路径和能力宏。

[窗口测试](../../test/x11_lifecycle.cpp)覆盖创建失败后重试、独立线程、工作线程在关窗和重新挂载期间更新控件。
[原生测试](../../test/x11_native.cpp)只向测试窗口发送事件，回读输入、拉伸、裁剪和背景重绘后的像素，
同时检查点击记录先于回调引发的文字更新。
