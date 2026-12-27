# ViewFerry 工作状态

**简体中文** · [English](../work_state.md)

[项目主页](../../README.md) · [路线图](../plan.md) · [协作指南](../CONTRIBUTING.md)

此页面是持续开发的恢复点。每个聚焦工作单元结束时，以及压缩会话上下文之前，都要更新此页面。代码以仓库和最近一次验证过的提交为准。

## 当前工作单元

- **工作单元** — Windows 与 Linux 桌面 SDK
- **分支** — `feature/continuous-development`
- **已验证实现** — `3ffda66`
- **状态** — 桌面示例与安装包通过了自动检查。真实显示和两台物理设备之间的网络验收仍待进行。
- **维护者** — ViewFerry 维护者

## Windows 与 Linux 桌面 SDK

- 两个后端均可绘制 [18 种控件](controls.md)，运行[展示厅](../../examples/docs/zh/README.md#控件展示厅)和[模拟下载管理器](../../examples/docs/zh/settings_download_demo.md)。`a1e9a52` 为 X11 增加有裁剪边界的 [Cairo 自绘](../../source/control/docs/zh/cairo_control.md)。`c476297` 把[查看器](../../source/observation_view/docs/zh/README.md)内置类型扩展到 13 种，表单输入保持禁用。自绘类型由本地注册绘制器。
- [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/52062099265) 两种配置各通过 160 项默认测试、7 项远程检查、4 个接入程序、8 项重建示例和 1 项显示工具检查。[Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/52062099275) 各通过 116 项 X11、60 项无原生后端、4 个接入程序与 9 项重建示例。[绘制检查](https://github.com/CarolDestiny/ViewFerry/actions/runs/52062099234)六组均通过。
- [SDK 验收](../measurements/zh/desktop_sdk.md)列出归档校验值、重新链接、动态检查结果和所需的实机条件。[打包工具](../../toolchain/package_sdk/zh/README.md)逐项比对内容。Windows GUI 测试放在独立执行机或 CI，私有桌面仍可能触发系统提示音。Linux 的输入检查使用 Xvfb。

## Direct2D 生命周期和 SDK 交付

- [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/52053348232) 两种配置各通过 158 项默认测试、7 项远程检查、4 个消费者、8 项重建示例和显示检查。[Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/52053348246) 各通过 81 项 X11、60 项可移植测试、4 个消费者和 3 项重建示例。[绘制检查](https://github.com/CarolDestiny/ViewFerry/actions/runs/52053348280)在三个平台通过。
- 两个解压包在同一台电脑的 Windows 和 WSL 互换主机与客户端。[测量记录](../measurements/zh/remote_station.md)包括菜单时序、中文链接路径和可选资源组的内存代价。工厂和注册失败三项检查用 MSVC 通过 15 轮，用 GCC 通过 12 轮。重复 Windows GUI 测试交给独立 CI 执行机，避免系统提示音干扰用户。

## 任务站与 Windows SDK 验收

- [任务站](../../examples/docs/zh/remote_station.md)连接 Windows 和 Linux X11。[测量记录](../measurements/zh/remote_station.md)区分应用记录、TLS 流量、主机资源和已知限制。客户端用本地绘制器还原 32 点活动曲线。默认构建不监听端口，也不要求 TLS。
- [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/52052097733) 两种配置各通过 157 项默认测试、7 项单独的远程检查、4 个独立消费者、8 项重建示例和 1 项重建显示检查。[Linux CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/52052097694) 各通过 X11 81 项、无原生后端 60 项、4 个消费者与 3 项重建示例。[三平台绘制](https://github.com/CarolDestiny/ViewFerry/actions/runs/52052097695)通过。独立 SDK 审查两种配置均通过 12/12。新类型和回调布局需要使用方重新编译。
- [显示检查](../../toolchain/display_check/zh/README.md)已在隔离桌面确认滑块越界移动、释放和调整窗口大小时持续绘制。两屏均为 120 DPI。[读取输入框](../../examples/text_edit_button_demo.cpp)每次激活都会把 Unicode 内容显示在标签并输出到控制台。

## 键盘新增下载任务

- [新增任务表单](../../examples/docs/zh/settings_download_demo.md#用键盘新增任务)支持双向 Tab 遍历、字段校验、回车和 Esc。测试区分菜单、组合输入和提交。Button、CheckBox 和 ComboBox 增加了虚函数，派生控件需要随 SDK 重新编译。
- [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/52043914435) 两种配置各通过 147/147、4 个独立消费者与 7 个重建示例。[Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/52043914424) 各通过 X11 68 项和可移植测试 58 项。[三平台绘制](https://github.com/CarolDestiny/ViewFerry/actions/runs/52043914409)通过。隔离桌面独立进程探针两种配置各运行五次，每次通过 38 项检查。组合输入用合成事件验证。

## 后台窗口显示

- [`show_inactive()`](../../source/main_windows/docs/zh/README.md#show_inactive) 显示预览窗时不主动请求激活。保留原有 `show()` 行为和 10 秒压力测试。[私有桌面对照](../measurements/zh/windows_sdk.md#后台窗口与私有桌面诊断)分别检查激活窗口、绘制和读回。
- 两种配置的 [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51888265759) 各通过 145/145，[Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51888265746) 各通过 X11 68/68、无原生后端 58/58。[绘制检查](https://github.com/CarolDestiny/ViewFerry/actions/runs/51888265801)在三个系统通过。WSL ASan 和 UBSan 通过 58/58。GCC 两种配置各连续三次通过 40 项聚焦测试，私有桌面全量各通过 137/145。仍有七项像素读回失败和一项常规显示压力测试超时。
- 两种 MSVC 配置各通过 4 项独立接入、6 项安装示例检查、6 项重建示例检查和 12 项独立审查。另有 4 项窗口测试各连续通过五次。Release 解压后全部 122 个文件与安装目录一致，其中 45 个公共头文件与 32 个示例文件也和仓库一致。中文空格路径复验通过 4 项接入和 6 项重建示例。未创建发布标签。

## 列表编辑和模型投递

- [展示厅编辑器](../../examples/gallery_list.hpp)使用 `ListSelection` 和带版本检查的更新与删除。`ac47f58` 在后台修改数据时保留草稿。`9d9aa98` 接入 F2，`3911af8` 支持 Unicode 选区快捷键。ListView 和 TextEdit 增加了虚函数，使用方需与库一起重新编译。
- `df7c27c` 新增[分两步停止绑定](../../source/binding/docs/zh/README.md#从窗口回调停止更新)的方式。`28e09f2` 修复 MSVC Debug 在复制监听器时注入分配失败导致的终止。`9d93b4b` 直接读回指定修订之后的记录。详见[实测与 SDK 验收](../measurements/zh/windows_sdk.md#在后台任务运行时编辑列表)。
- 两种配置的 [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51887162024) 各通过 142/142，[Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51887161917) 各通过 X11 67/67、无原生后端 58/58。[绘制检查](https://github.com/CarolDestiny/ViewFerry/actions/runs/51887162002)在三个系统上通过。WSL ASan 和 UBSan 通过 58/58。GCC 两种配置各连续三次通过 36 项聚焦测试，私有桌面全量各通过 134/142。七项像素读回失败，36 窗口测试超时后单独运行通过。

## 可编辑控件和展示厅后台任务

- `87d66b8` 支持按稳定键保持 ComboBox 选择，TextEdit 收到相同内容时保留光标。[控件能力表](controls.md)列出 Windows、X11 和只读重建的支持范围。`8cb2352` 支持用 Home 和 End 将滑块移到两端。
- `38020aa` 增加[重复启动测试](../../examples/test/gallery_task.cpp)，按稳定时钟安排进度更新。[SDK 验收记录](../measurements/zh/windows_sdk.md)覆盖 121 个解压文件、三轮外部运行、独立任务探针、45 个公共头文件的独立编译、中文空格路径复验和两种 MSVC 配置各 12 项独立审查。试用包仅保存在本机，未创建发布标签。
- 两种配置的 [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51883470144) 各通过 134/134，[Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51883470076) 各通过 X11 64/64、无原生后端 55/55。[绘制检查](https://github.com/CarolDestiny/ViewFerry/actions/runs/51883470098)在三个系统上通过。WSL ASan 和 UBSan 通过 55/55。GCC 独立桌面两种配置各连续三次通过 21 项聚焦测试，完整套件均为 126/134。七项像素读回仍失败，36 个窗口的压力测试超过 CTest 时限，单独运行通过。

## 菜单命令和背景绘制

- `2db98e9` 拒绝带内嵌 NUL 的菜单 ID，`5a4a5b7` 接入[项目绑定](../../source/binding/docs/zh/README.md)，`36054b2` 在更新行时检查版本。`66f1989` 让展示厅在选中行后才启用重命名和删除。`928047f` 修正弹窗测试同步，Debug 和 Release 分别连续通过 150 次与 100 次。最初打断高亮的具体消息尚未确定。
- `3dc15ac` 直接使用绘制 DC 更新纯背景 Panel。[八个 Panel 的局部重绘](../../toolchain/panel_probe/zh/README.md)提交耗时中位数从 0.566 降至 0.171 毫秒。实屏帧间隔需单独测量。
- 两种配置的 [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51881136824) 各通过 129/129，[Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51881136764) 各通过 X11 61/61、无原生后端 52/52。[绘制检查](https://github.com/CarolDestiny/ViewFerry/actions/runs/51881136778)通过。`d1f3e6a` 修复分配失败注入测试，WSL ASan 和 UBSan 下通过 52/52。
- GCC 和 MSVC 迁移安装各通过 4 项独立接入。MSVC 两种配置均验证 43 个头文件、两组各 6 项示例检查和 12 项独立审查。Release 解压包 118 个文件与安装目录一致。GCC 独立桌面各通过 121/129，仍有同样七项像素读回失败和一项生命周期超时。

## 表单集成验收

- 两种配置的 [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51879159241) 各通过 125/125，[Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51879159265) 各通过 X11 59/59、无原生后端 50/50。[绘制检查](https://github.com/CarolDestiny/ViewFerry/actions/runs/51879159299)在三个系统上通过。
- MSVC 两种配置均从空目录构建，各通过 4 项接入、6 项安装示例、6 项重建示例和 12 项独立审查。[Release 试用包](../measurements/zh/windows_sdk.md)解压后 116 个文件与安装目录一致，仍属开发版。
- 本机 GCC 独立桌面各通过 117/125。仍有七项像素读回失败和一项 10 秒生命周期超时。两次全量测试中 `combo_box.interaction` 均通过，另一次 Debug 复跑却未能高亮菜单第二行。

## 表单回调恢复点

- `9838e92` 增加 TextEdit 和 ComboBox 编辑通知。Windows 后端先释放输入法上下文再执行回调，重入后丢弃过时的预览。`ecec39d` 为 Slider、CheckBox、RadioButton、ToggleSwitch 和 TabView 增加本地输入通知。程序设置和回放不触发业务回调。重复拖动时，两个实际变化的观察修订从 655 条降至 2 条。
- `90feb1c` 将[展示厅表单](../../examples/gallery_inputs.hpp)接入文件名与镜像预览、限速和滚动位置，示例按钮改用有类型的捕获，工作线程通过原子变量读取速度。[联动测试](../../examples/test/gallery_inputs.cpp)向当前聚焦的控件发送定向消息。
- Windows GCC Debug 和 Release 在独立桌面各通过 10/10 项聚焦测试，日志为 `build/next-debug/checkpoint.log` 与 `build/next-release/checkpoint.log`。上一份 `f2a7690` 的 [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51877660764)、[Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51877660772) 和[绘制检查](https://github.com/CarolDestiny/ViewFerry/actions/runs/51877660778)全绿。该版本本机独立桌面各通过 110/118，七项像素检查失败，一项生命周期超时。
- `f0bd737` 试用包早于这批虚接口改动。使用方和库都需要全新构建。未发布或打标签，实体鼠标捕获、跨屏 DPI 和帧间隔仍待实机验收。

## 传输分批与本机运行时修复

- `fa6df1e`、`e03e874` 和 `479bb1c` 按帧数与字节数限制[只读传输](../protocol/zh/observation_read_only.md)。2,079 条积压经过一次断线，按 1,024、1,024 和 31 条续传。两种配置均通过 [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51876557671) 115/115 和 [Linux CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51876557635) X11 57/57、可移植配置 48/48。
- `30fc6a3` 在保留全部修订的前提下降低[历史内存占用](../measurements/zh/observation_storage.md)。`3814303` [退出拖拽](../measurements/zh/resize_exit.md)时保留已有脏区。`f2a7690` 保证在重入写入时内置模型通知内容稳定，清理失效订阅。
- Windows GCC Debug 和 Release 七项聚焦测试各连续通过三次，四项已安装接入测试均通过。隔离桌面全量均为 110/118，仍有此前七项像素读回失败和一项窗口压力超时。

## 本机历史读回

- `11aee95` 和 `ff419b4` 提供 `ObservationHost::read_page` 与 `MainWindows::observation_page`。游标绑定当前窗口生命周期，首批确定截止修订。写入可同时继续，宿主保留全部历史。
- [六轮各 20 万条记录的读回](../measurements/zh/observation_pages.md)均通过逐条校验。每批 1,000 条和全量读取的记录缓冲区分别为 168,000 和 33,600,000 字节。最长单次调用的中位数分别为 0.167 和 7.503 毫秒。
- GCC Debug 和 Release 四项聚焦测试连续通过三次，迁移后的四项接入测试均通过，独立桌面各通过 105/113，仍有相同的七项像素检查失败和生命周期超时。Win32 与 X11 的跨线程分页测试各连续通过 12 次。

## Windows SDK 扩展

- `7a6585e` 和 `0c5c37e` 支持自定义模型的有序通知。`e4f9fad`、`385bcfa`、`4b84156` 和 `35be054` 增加 Direct2D 原生自绘、上下文菜单与展示厅图表。`d30b2dc` 支持包版本匹配。`6af9f3f` 测量历史保留并提供独立桌面启动器。`e8f4b4a` 让显示命令无需同步绘制全部子控件。
- [复验报告和步骤](../measurements/zh/windows_sdk.md)。两种配置均通过 Windows CI 111/111、Linux X11 53/53、可移植配置 46/46 和 MSVC 独立审查 12/12。本机 GCC 隔离桌面各通过 103/111，七项像素检查失败，36 个窗口的压力测试超过 10 秒，单独运行通过。
- 本地 Release 包 `build/ViewFerry-win64-msvc-0.1.0-f0bd737-review.zip`，共 115 个文件，基于开发分支验证。[历史保留测量](../measurements/zh/observation_retention.md)显示，一次性读回 20 万条变化时，副本会额外占用约 32.1 MiB。

## Windows 集中修复

- `ab595dd` 让仅消息窗口在原生模态循环和顶级窗口关闭后继续处理请求。`wait_closed()` 等待子控件解除挂载。`8fd4c36` 增加管理器菜单关窗测试。`08a5a05` 优先把滚轮消息交给指针下的控件。`e446775` 保持 Windows SDK 静态链接。`f66f870` 统一头文件声明和接口文档。
- [复验报告](../measurements/zh/windows_stabilization.md)记录两种配置的独立安装版检查 12/12、[Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51524070117) 全量 106/106。本机隔离桌面 GCC 各通过 98/106，7 项像素检查失败，36 窗口压力测试超过 10 秒。压力程序单独运行通过。实际鼠标捕获、跨屏 DPI 和帧率仍待实机验收。
- 本机 Release 试用包为 `build/ViewFerry-win64-msvc-f66f870-review.zip`。解压核对 111 个文件与安装目录一致。展示厅和管理器菜单关窗检查均通过。

## `827cb13` 的 Windows 审查结果

- [审查报告与控件能力矩阵](../measurements/zh/windows_release_review.md)记录了复现步骤、安装包接入、关闭时序、绘制和测试缺口。安装后的展示厅和模拟下载管理器均在隔离桌面上运行。
- MSVC 19.51 的 Debug 和 Release 各通过 2 项独立接入、5 项安装版示例和 5 项重建示例。全量隔离测试 Release 91/99，Debug 首轮 90/99、复跑 91/99。R9 的 Windows CI 在同一份实现上各通过 99/99。
- 新增的独立审查用例两种配置各通过 7/12。下拉菜单展开时，3 个 SDK 请求和管理器退出路径超时。另一个用例证明子控件销毁回调尚未结束时 `wait_closed()` 就可能返回。审查用例独立于仓库注册的测试。

## R9 验收

- `0bd994b` 增加 Linux 控件路由和四种 Cairo/Pango 默认绘制。`4d6da36` 将[任务计数器](../../examples/button_demo.cpp)改为跨平台 C++11 示例。`28a1d81` 将 [X11 后端](../../source/main_windows/docs/zh/linux_x11.md)接入 Windows 已有的窗口命令、布局、观察、权限检查和点击回执。公共头文件没有改动。
- `712e6f8` 在 [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51516506944) 两种配置各通过 99 项测试、2 个安装后消费者和 5 个重建示例测试。[Linux CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51516507570) 各通过 51 项 X11 测试、44 项可移植测试、2 个消费者和 1 个重建示例测试。[绘制 CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51516507066) 在 Windows、Ubuntu 和 macOS 通过。移动安装目录后，用 GCC 的 C++11 和 C++17、MSVC 的 C++14 和 C++17 分别验证全部 39 个头文件。
- WSL Ubuntu 26.04、GCC 15.2 的结果与 Linux CI 一致。两种配置各在 Xvfb 的 `-noreset` 模式下将 8 项窗口和示例测试重复 50 次。原先绘制后重新开窗可触发 Cairo 断言，已在断开 XCB 连接前结束对应的 Cairo 设备。虚拟鼠标在 448 × 236 的窗口点击一次，拉宽到 560 × 270 后再点击新增区域。原生画面依次显示完成 0、1、2 项任务，随后通过窗口管理器关闭。
- Windows GCC 16.2 的 Debug 和 Release 各通过 7 项针对性测试。隔离桌面全量各通过 91/99，与 R8 相同的 7 项像素检查失败，`main_windows.repeated_lifecycle` 超时。两个配置及解压后的 MSVC 19.51 静态运行库版本均实际开窗，按钮宽度从 392 变为 504，接收两次定向点击后正常退出。全程没有切换用户桌面。
- `VIEW_FERRY_X11` 需要显式开启。已覆盖 Button、Label、CheckBox、ProgressBar、自绘 Control 和 ObservationView。其他内建控件会明确返回挂载失败。完整控件展示厅、下载管理器和命名管道示例仍需 Windows。依赖和命令见[快速入门](quick_start.md)。

## R8 验收

- `cb6140b` 增加 [VFIA v1](../protocol/zh/observation_interaction.md)、过滤查询和主机授权。`05e2618` 把 `MainWindows::interact` 接入所属 UI 线程。本地点击、获准的控制端和脚本 Agent 共用一份 `Button::on_click`。观察日志中点击在前，回调引发的属性变更在后。目标缺失、过期、禁用或越权时不执行业务回调。
- `669716b` 添加[审批示例](../../examples/docs/zh/README.md)和 SDK 验证。运行 `view_ferry_interaction_demo.exe --smoke`，主机执行后故意断开管道，控制端重连查回执并重放请求。控制端和 Agent 合计只产生 2 次审批。只读身份无法再增加计数。实窗查看端接收 R7 增量，控制端轮询小型过滤快照。Windows 安装包现有 39 个公共头文件、10 个可执行程序。
- GCC 16.2 的 Debug 和 Release 在 Windows 独立桌面下各通过 28 项聚焦测试。`main_windows.interaction`、`observation.interaction_wire` 和 `examples.interaction` 分别用 `--repeat until-fail:20` 连续运行，两种构建均通过。全量 `ctest --preset debug` 和 `ctest --preset release` 各通过 90/98。未通过的 7 项像素检查和 `main_windows.repeated_lifecycle` 超时与 R7 相同。没有切换用户桌面或使用实体输入。
- 独立桌面实窗检查确认主机 5 个子控件、控制端 4 个、查看端 3 个。三个来源各增加一次计数，只读按钮保持禁用。Debug、Release 和解压后的 MSVC 19.51 静态运行库版本均通过两种关闭顺序测试。Agent 收到最终状态后，主机不再额外等待它重连。
- [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51512349728) 在 `669716b` 上使用 MSVC 19.44，两种配置各通过 98/98，另各通过 2/2 个安装后消费者与 4/4 个重建示例。[绘制 CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51512349732) 的 6 项作业通过。本机 GCC 移动安装路径后通过相同的包验证，全部公共头文件分别用 C++11、C++17 独立编译。WSL Ubuntu GCC 15.2 两种配置各通过 44/44 项可移植测试和 2/2 个消费者。
- 当前仅支持可信的 Windows 本机进程，动作仅开放无参数的 `click`。每扇窗口为每个实际执行过操作的客户端保存一份内存回执。结果未确认时，先查询回执并核对状态，再决定是否发起新动作。未接入跨机器网络、重启后持久去重或外部模型。

## R7 验收

- `88b8d06` 为 [MainWindows](../../source/main_windows/docs/zh/README.md) 接入过滤批次。共享全部控件时也会过滤隐藏字段。拒绝循环父级和超出帧内容的元素数量，修复删除多层子树残留孤立节点的问题。连续修订可直接定位保留日志的起始位置。
- `d59ea51` 增加 [VFRO v1 与 Windows 管道](../protocol/zh/observation_read_only.md)。`1191371` 引入 [ObservationView](../../source/observation_view/docs/zh/README.md)。`93b8a8c` 提供[双进程示例](../../examples/docs/zh/README.md)和安装包检查。现有 Windows 安装包包含 28 个导出目标、37 个头文件和 9 个程序。
- `cmake --preset debug`、`cmake --build --preset debug` 及对应 release 命令完成构建。用隔离桌面执行 `ctest --test-dir build/debug -R "^(observation[.]|observation_view[.]|main_windows.observation|examples.read_only)"`，两种配置各通过 23/23。`ctest --preset debug` 与 `ctest --preset release` 各通过 87/95，失败项与 R6 隔离桌面一致，含 7 项像素检查与一次 `main_windows.repeated_lifecycle` 超时。
- 独立桌面实窗检查确认主机 7 个子控件、查看端 6 个，其中按钮和复选框禁用。主机改成 638 × 424 后查看端尺寸一致。修复先关查看端时主机误报断线，Debug 和 Release 分别用两种关闭顺序各跑 4 次，共 16 次通过。全程没有切换输入桌面。
- [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51508676773) 在 `93b8a8c` 上用 MSVC 19.44 运行，Debug 和 Release 各通过 95/95。另各通过 2/2 个安装后消费者和 3/3 个重建示例。[绘制 CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51508676663) 通过。GCC 16.2 在本机移动安装目录后也通过这两组检查，37 个公开头文件在 C++11 和 C++17 下各独立编译一次。WSL Ubuntu GCC 15.2 严格 C++11 两种配置各通过 43/43，外部消费者各通过 2/2。Linux 仍只验证可移植逻辑和无原生后端时的行为。
- [五轮测量](../measurements/zh/r7_read_only.md)每轮各确认 100 次单字段变化。单次两位数进度更新载荷 24 字节，帧 52 字节，管道双向共 128 字节。实测验证漏发、快照恢复、断线续传、私有控件变更和客户区调整。只支持可信本机进程，原生重建范围为标签、进度条、按钮和复选框，其余类型显示占位。跨机网络、远程触发业务回调、主题同步和自定义绘制回放还未接入。窗口线程仍负责编码，主机保留完整历史。

## R6 验收

- `eeef0de` 修复测试的编译兼容性。`02e3bb8` 加入[包配置](../../toolchain/ViewFerryConfig.cmake.in)、[模块导出列表](../../source/CMakeLists.txt)、[独立示例工程](../../examples/CMakeLists.txt)和[双语快速入门](quick_start.md)。`61ecf7b` 加入[独立消费者](../../toolchain/installed_consumer/)和 [Windows CI](../../.github/workflows/package.yml)。
- 按快速入门执行 `cmake -S . -B build/sdk -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF`、`cmake --build build/sdk` 和 `cmake --install build/sdk --prefix "build/ViewFerry SDK"`。中英文代码块一致，按钮示例已通过严格 C++11 编译。Windows 默认安装包提供 27 个导入目标、26 个静态库、34 个头文件、七个示例程序、示例源码、双语指南、LICENSE 和 NOTICE。当前尚未指定发行版本号。不同配置和工具链使用独立安装目录，运行时 DLL 由对应工具链提供。
- 本机验证了 GCC 16.2 的 Debug、Release，以及 LLVM-MinGW 22.1.8 和 MSVC 19.51 的 Release。将安装目录改到含空格的新路径，运行安装好的两个 `--smoke`，再用安装的源码重建全部示例并运行两项示例测试。按[开发规范](CONTRIBUTING.md#验证安装包)打开 `VIEW_FERRY_CONSUMER_CHECK_HEADERS=ON`，每个头文件单独编译，C++11/17 消费者通过，MSVC 使用 C++14/17。另验证了只装库、自定义 `libs` 与 `public_api` 路径，以及宿主通过 `add_subdirectory` 接入时默认不引入测试、示例和安装规则。
- [Windows CI 记录](https://github.com/CarolDestiny/ViewFerry/actions/runs/51505213178)对应 `61ecf7b`。MSVC 19.44 的 Debug 和 Release 各通过 90/90，并分别通过 2/2 安装后消费者和 2/2 重建示例检查。[绘制 CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51505213004)六项任务全部通过。WSL Ubuntu、GCC 15.2 的两种配置各通过 41/41 和外部消费者 2/2。Linux 仍按不支持创建原生窗口的契约验证。三项观察层测试因聚合初始化单独使用 C++14，库和公开头文件仍兼容 C++11。
- 本机用 `cmake --preset debug`、`cmake --build --preset debug` 和对应 Release 命令构建。为避免抢占用户输入，在独立 Win32 桌面运行 `ctest --preset debug` 和 `ctest --preset release`。十项专项测试通过。R5 基线和 R6 的两个配置在此环境中均为 82/90，七项像素检查失败，`main_windows.repeated_lifecycle` 超时。另一次 Release 整套执行中 `combo_box.interaction` 也发生超时，随后单独连续十次和整套重跑均通过该项。可见窗口以 Windows CI 结果验收，原有断言和超时限制保持不变。

## R5 验收

实现提交为 `065dbe5`（列表）、`d8ac746`（滚动重绘）和 `bd8ac08`（下载管理器与测试）。

- [模拟下载管理器](../../examples/docs/zh/settings_download_demo.md) 沿用 `view_ferry_settings_download_demo` 目标。[任务调度](../../examples/download_manager/queue.cpp)、[新建表单](../../examples/download_manager/add_dialog.cpp)和[窗口展示](../../examples/download_manager/manager.cpp)均在应用层实现。一个工作线程同时推进最多四个模拟任务，无需调用控件。管理器根据快照更新变化的行和绑定的进度。活动日志保留最近 64 条，任务和模型历史在内存中可持续增长，退出时释放。
- 管理器、小窗和新建表单各自拥有 UI 线程。主窗口销毁时，更新请求可能先于子控件销毁通知返回失败。应用会核对窗口状态再决定是否报错。[隐藏窗口测试](../../examples/download_manager/smoke.cpp)覆盖六轮更新与关窗并发、表单未关闭时销毁主窗口，以及重开窗口后恢复进度。[队列测试](../../examples/download_manager/queue_test.cpp)覆盖优先级、并发上限、取消、重试、停止与重启，以及四线程并发提交 128 个任务。
- [ListView](../../source/list_view/docs/zh/README.md) 支持选择变化回调和模型更新期间的滚轮浏览。按四行测量首选高度，避免窗口缩窄后沿用上次拉伸的高度。`source/control/src/control_geometry.cpp` 在移动有子窗口的容器时禁止复制旧像素。[滚动像素测试](../../source/scroll_view/test/scroll_repaint.cpp)检查嵌套页脚滚动前后的像素，测试窗口需保持可见且无遮挡。
- 已运行 `cmake --preset debug`、`cmake --build --preset debug`、`ctest --preset debug` 及对应 Release 命令。两种配置各通过 15 项专项测试和 90 项完整测试。GCC 16.2 使用 `-pedantic-errors` 对全部 34 个公共头文件分别做 C++11 和 C++17 独立检查。另用 `cmake --preset debug -B build/r5-std -DCMAKE_CXX_STANDARD=11 -DCMAKE_CXX_STANDARD_REQUIRED=ON -DCMAKE_CXX_EXTENSIONS=OFF -DBUILD_TESTING=OFF` 和 `cmake --build build/r5-std` 构建严格 C++11 的库和示例，管理器与 Gallery 均通过 `--smoke`。
- 实窗验证新建、暂停、失败、重试、日志、优先级、切换主题、窄窗滚动和并发更新期间关窗重开。改用稳定时钟的固定时间点调度后，Release 执行 `view_ferry_download_queue_test.exe --cadence` 测得 100 次队列更新的平均间隔为 16.17 毫秒。此前使用相对等待时，本地探针测得 31.45 毫秒。以上仅代表模拟任务更新间隔。本轮未验证屏幕实际帧率、真实下载、跨进程持久化、Linux 或其他工具链。

## R4 验收

- `source/layout` 和 `source/panel` 增加内容尺寸、上下限、边距、锚点、对齐、加权行列、等宽网格和窄窗断点。[设置页](../../examples/settings_download_demo.cpp) 和 [Gallery](../../examples/control_gallery_demo.cpp) 现由容器测量和排列。
- `source/control` 和 `source/main_windows` 在原生尺寸回调前更新父级几何。排列期间，同窗口的控件请求直接在 UI 线程执行，修改控件树会被拒绝。文本更新合并重排请求。默认绘制直接使用[窗口主题](../../source/control/docs/zh/theme.md)、原生画刷和 DirectWrite 度量，悬停过渡由计时器推进。自定义绘制保持独立，ComboBox 原生弹出菜单沿用 Windows 外观。
- `source/scroll_view`、`source/tab_view` 和 `source/toolbar` 支持嵌套重排。内置竖向滚动条可选，最多预留 12 个客户区单位，派生滚动视图保留自己的绘制路径。列表长行使用省略号，最新一条模拟下载记录还会在列表上方完整换行显示。
- 运行了 `cmake --preset debug`、`cmake --build --preset debug`、`ctest --preset debug` 和对应 Release 命令。专项检查覆盖两个示例、容器测量、控件命中、主题像素、状态过渡、滚动和两套消费者。早期滚动条捕获测试会受到无关鼠标移动干扰，改为在一次 UI 回调内派发每组模拟手势后，Release 连续通过 10 次。
- GCC 使用 `-pedantic-errors` 对 34 个公共头文件分别做 C++11、C++17 独立检查，上一阶段的聚合初始化问题已修正。另用 `cmake --preset debug -B build/r4-std -DCMAKE_CXX_STANDARD=11 -DCMAKE_CXX_STANDARD_REQUIRED=ON -DCMAKE_CXX_EXTENSIONS=OFF -DBUILD_TESTING=OFF` 配置并构建严格 C++11 版本的库和示例，两个响应式示例均通过该构建下的 `--smoke`。
- 手动缩窄两个窗口、切换主题、运行后台任务，核对了滑块、标签页、文字换行和嵌套滚动条。自动化使用 96、120、144 和 192 DPI 通知以及 14、18 两种字号。未实测物理跨屏移动、Linux 或其他编译器。进程 DPI 策略由应用决定，固定高度项目仍需为大字号留出空间。

## R3 验收

- `source/control`、`source/main_windows` 和 `toolchain` 覆盖目标恢复、脏区外像素保留、绘制中的 DPI 变化和[呈现基准](../measurements/zh/r3_presentation.md)。合并呈现在计入桌面合成等待后没有稳定优势，保留独立子窗口。DXGI ETW 采集被拒绝。未实测物理设备移除、跨屏移动和显示器实际出帧延迟。
- `source/model`、`source/binding` 和 `source/list_view` 现在一起读取快照及修订号，取消时等待观察者退出，合并回调内的写入，并按稳定键保留选择。内存中的历史记录仍无容量上限。
- 可编辑 ComboBox、分组 RadioButton、Menu 和 TabView 补齐了键盘和指针交互。焦点遍历跳过展示控件、禁用和隐藏控件。Dialog 等待关闭回调，并拒绝自等待。原生对话框内容、父窗口输入屏蔽和子菜单显示由应用负责。输入法组合使用模拟消息，未手工验证真实输入法和剪贴板。
- `examples/settings_download_demo.cpp` 只使用公共接口。手动运行的两次任务分别保留了不同的镜像设置。Gallery 实测了列表实时编辑、单选组控制滑块读数和点击标签切换页面。
- 已执行 `cmake --preset debug`、`cmake --build --preset debug`、`ctest --preset debug` 以及对应的 Release 命令。先跑专项测试再跑全套。恢复测试连续通过 10 次，生命周期测试连续通过 5 次。全部 33 个公共头文件分别用 GCC 的 `-std=c++11` 和 `-std=c++17` 加 `-pedantic-errors` 独立检查通过。C++11/17 消费者链接默认工具链构建的库。另行尝试将整个库实现强制为 C++11 时遇到已有的 `LayoutValue` 聚合初始化限制。未运行 Linux 测试。

## 历史工作

- 完成 R2 绘制验收。原生控件只初始化一次目标背景，后续帧只清理脏矩形，
  并在匹配的 D2D 裁剪下绘制。CPU 表面回退路径使用相同的呈现裁剪。尺寸没有
  变化的帧不再调用 `ID2D1HwndRenderTarget::Resize()`。
- 增加按目标缓存的实色画刷、按控件缓存的 DirectWrite 格式和按 generation
  管理的 Image 位图缓存。目标调整大小、设备丢失恢复、呈现模式切换或 DPI 通知
  都会在下一帧前使相关资源失效。
- 在 `control.lifecycle` 加入原生绘制回归测试，确认 8×8 失效只改变失效区域，
  后续 `WM_DPICHANGED` 能重建并呈现目标。Debug 和 Release 全套测试仍为 79/79。
- R2 审查记录见[英文](../measurements/r2_rendering.md)和[简体中文](../measurements/zh/r2_rendering.md)。

- 修复 Win32 + Direct2D 后端的交互式拉伸重绘。顶级窗口自己绘制暴露像素，
  子控件禁止 `WM_ERASEBKGND`，子控件 `WM_SIZE` 只使变化的子控件失效，顶级拉伸
  不再让整棵后代树失效。D2D 目标在 `EndDraw()` 丢失后仍会自动请求下一帧重建，
  原生移动或调整大小期间的子窗口目标使用立即呈现，避免串行等待呈现。
- 顶级窗口存在时，让跨线程控件请求走窗口消息路径，使同步的后台更新能够继续经过
  Win32 移动或调整大小模态循环。窗口销毁时会排空已投递的窗口请求，后续清理请求回退到线程消息队列。
- 增加双语执行计划 `docs/plans/control_library_execution.md`。
- 完成 VF-03 借用式父子挂载、焦点切换、子控件解除后状态、关闭清理以及解除期间请求拒绝的覆盖，新增 `main_windows.focus` 和 `main_windows.nested_close`。
- 保留原生父子窗口销毁回调顺序为实现细节。测试要求两个控件都解除挂载并各自收到一次销毁回调，不要求固定的 Win32 顺序。
- 增加公共 `label` 和 `separator` 模块、双语模块文档、C++11 公共头文件检查、脱离窗口行为测试和 Win32 生命周期测试。Label 校验 UTF-8 并发布 `text`，Separator 发布水平或垂直 `orientation`。
- 增加模型绑定合同和组合控件设计说明，记录 revision 缺口、回调寿命要求、借用式子控件管理边界、滚动状态和焦点规则，再实现对应公共接口。
- 增加公共 `image` 模块，提供预乘 BGRA8 像素快照、Direct2D 位图呈现、状态发布和生命周期测试。
- 在 `ValueModel` 和 `ItemModel` 上增加 `revision()`，内置可变模型提供线程安全实现，旧派生模型通过默认零 revision 保持源码兼容。
- 增加公共 `check_box` 和 `toggle_switch` 模块，提供布尔状态、observation 发布、键盘和鼠标激活、Direct2D 绘制及生命周期测试。
- 增加公共 `radio_button`、`combo_box` 和 `slider` 模块。RadioButton 保持组内互斥由上层显式管理，ComboBox 在加载项目时保持 `NO_SELECTION` 并支持可编辑 UTF-8 文本，Slider 支持步进、方向和值限制。
- 增加独立于后端的 `binding` 模块。它串行应用初始和较新的模型 revision，在解绑时等待活动回调，阻止旧 generation，并通过 `last_error()` 暴露目标失败。
- 增加借用式子控件管理接口。Control 可以查询父控件和直接子控件数量，派生复合控件可以通过所属 MainWindows UI 线程挂载和解除借用子控件。
- 增加公共 `panel` 和 `scroll_view` 模块。Panel 保存 pending 借用子控件并在 relayout 时应用 LayoutConstraints。ScrollView 管理一个借用内容控件、内容和视口尺寸、限制偏移以及 observation 状态。
- 增加公共 `tab_view` 和 `toolbar` 模块，提供借用式页面或项目管理、可见性或布局处理、observation 状态、Direct2D 呈现和生命周期测试。
- 增加 `examples/settings_download_demo.cpp`，使用模拟下载任务、公共控件、`MutableValueModel` 和 `ValueBinding`，让工作线程逻辑与窗口 UI 线程分离。
- 增加公共 `status_bar` 和 `list_view` 模块。StatusBar 发布文本和限制进度。ListView 订阅 ItemModel revision，忽略旧回调，支持选择、键盘导航并通过 Direct2D 绘制模型项目。
- 增加与后端无关的 Menu 和 Dialog 合同，记录动作来源、owner 窗口、关闭竞争、模态和结果寿命规则。
- 增加 Menu 和 Dialog 第一版实现。Menu 校验项目、暴露动作来源、发布动作并支持脱离窗口操作。Dialog 实现 modeless/modal 状态转换、结果保持、关闭回调和 join 语义，不新增第二个原生 HWND。
- 增加独立于后端的 `model` 模块，包含可编辑值模型和项目模型、单调 revision、
  变化历史以及可取消订阅。
- 增加公共 `progress_bar` 模块，提供范围和值接口、observation 属性、Direct2D
  绘制以及 Debug/Release 生命周期测试。
- 把 `examples/download_demo.cpp` 从私有进度控件迁移到 `ViewFerry::ProgressBar`。
- Windows Debug 和 Release 都通过 77/77 个注册测试，包含 C++11 和 C++17 公共头文件
  检查。当前 shell 未运行 Linux，因为缓存 preset 指向无法访问的
  `/mnt/d/project/ViewFerry`。

- 在 main_windows 模块中加入 `main_windows.two_windows`。
- 从工作线程构造两个窗口，同时验证调用方仍能推进自己的计数。
- 验证两个窗口拥有不同的 UI 线程，关闭其中一个不会影响另一个窗口的继续显示操作，两个运行时都能正常销毁。
- 加入 `view_ferry_two_windows_demo`，打印调用方计数、两个生命周期状态，关闭第一个窗口后继续报告第二个窗口，最后清理两个运行时。
- 加入同步的 `set_title()` 和 `title()`，处理 UTF-8 转换和无效输入，并补齐双语模块文档。
- 从调用方线程和窗口 UI 线程中的控件回调分别验证标题读写。
- 加入 `main_windows.repeated_lifecycle`。它运行 12 组、每组三个窗口，检查每组结束后不残留 ViewFerry 窗口，并记录 36 个不同的 UI 线程标识。
- 一次 Debug 运行记录到用户对象 `1 -> 2`、GDI 对象 `0 -> 9`、提交字节 `1,241,088 -> 2,084,864`。Release 运行记录到用户对象 `1 -> 2`、GDI 对象 `0 -> 9`、提交字节 `1,253,376 -> 2,072,576`。
- 资源样本显示本进程出现了一次性增加。这只是观察结果，不能据此认定存在泄漏或得出稳定的资源预算。
- 加入 `main_windows.user_close`。测试记录原生 UI 线程，投递 `WM_CLOSE`，检查 `CLOSING` 状态和被拒绝的标题更新，然后验证 `destruct()` 能回收 UI 线程，同一对象可以再次构造。
- 加入 `main_windows.creation_failure`。测试注册同名冲突类，检查 `WINDOW_CLASS_REGISTRATION_FAILED`，移除冲突后再次构造并正常销毁。
- 在 MainWindows 公开契约中加入 `set_position()`、`position()`、`set_size()` 和 `size()`。位置使用窗口外框的屏幕坐标，尺寸使用客户区像素，并把客户区尺寸转换成原生外框尺寸。
- 扩展生命周期测试，验证位置精确往返、客户区尺寸精确往返、零尺寸拒绝、失败时保留输出，以及关闭期间返回 `WINDOW_CLOSING`。
- 在 MainWindows 公开契约中加入 `wait_closed()`。它等待原生 `WM_DESTROY` 通知，但不停止 UI 消息循环，从所属 UI 线程调用返回 `SELF_JOIN`。
- 扩展 `main_windows.user_close`，让 `WM_CLOSE` 之后排入标题更新，验证更新返回 `WINDOW_CLOSING`，再等待关闭通知并确认原生窗口消失。
- 加入 `main_windows.placement`。它枚举显示器工作区，把顶级窗口移动到每个工作区原点并验证位置往返，当前虚拟桌面存在负坐标时也会覆盖。
- 记录后端保留当前 Win32 坐标空间，不会在窗口跨显示器时悄悄重缩放位置。需要物理像素策略的应用必须在构造窗口前确定进程 DPI 策略。
- 在双语设计稿中加入文本编辑契约。建议的公开值接口是 `set_text()` 和 `text()`，包含 UTF-8 校验，并规定状态回放不能隐式触发业务回调。
- 加入 `text_edit` 模块，提供公开的 `TextEdit` 控件、UTF-8 校验以及同步的 `set_text()`／`text()` 请求。
- 加入 `text_edit.text`，验证未挂载值和无效更新保留旧值。加入 `text_edit.lifecycle`，验证挂载前值、挂载期间工作线程更新和卸载后值保持。
- 在源码树和根目录包含说明中登记 text edit 模块。
- 加入 Windows DirectWrite 绘制路径。它转换已经校验的 UTF-8 值，在现有 Direct2D 子窗口目标中绘制单行文本，并在值更新成功后使控件失效。
- 扩展 `text_edit.lifecycle`，显示父窗口，让初始值和工作线程更新都有机会经过绘制路径。
- 加入 `Control::on_text_input()` 和 `TextInputEvent`，从 Win32 `WM_CHAR` 解码代理对。
- 加入 `TextEdit` 末尾追加输入和按 UTF-8 码点删除的 Backspace 行为。生命周期测试覆盖 ASCII、BMP Unicode、代理对和删除一个码点。
- 加入 DirectWrite 文本布局测量和焦点光标线。生命周期测试把焦点切换到第二个文本控件再切回，覆盖失焦和重绘路径。
- 加入 `set_selection()` 和 `selection()`，使用左闭右开 Unicode 码点范围。生命周期测试覆盖有效和非法范围、文本输入替换以及 Backspace 删除。
- 通过 UTF-8 码点边界到 DirectWrite UTF-16 命中测量的映射加入焦点选区绘制。长文本继续由已有文本区域裁剪。
- 在控件回调契约中加入 `TextCompositionPhase` 和 `TextCompositionEvent`。Windows 后端把 `GCS_RESULTSTR` 和 `GCS_COMPSTR` 转成 UTF-8；两者同时出现时先发送结果，再发送新的预览。
- 加入 `TextEdit` 组合状态。预览更新只影响 DirectWrite 呈现，提交会替换当前码点选区并移动插入点。取消、失焦、`set_text()` 和 `set_selection()` 会清除未提交预览。
- 扩展 Windows 生命周期测试，关联 IME 上下文，发送空预览、`WM_IME_ENDCOMPOSITION` 和失焦取消，并确认已提交值保持不变。
- 加入 `copy_selection()`、`cut_selection()` 和 `paste()`。剪切和粘贴会替换逻辑选区，剪贴板占用或格式失败返回 `WINDOW_OPERATION_FAILED`。
- 加入锁定剪贴板测试路径，覆盖复制、剪切和粘贴失败，不覆盖现有剪贴板内容。
- 在 Windows 上重新配置并构建 Debug 和 Release 预设。
- 加入前向 Delete 编辑。生命周期测试覆盖插入点删除和选区删除，并在 IME 检查前恢复原有文本状态。
- 加入左右方向键移动。生命周期测试覆盖双向移动、选区折叠，并在 IME 检查前恢复原有文本状态。
- 为 `KeyEvent` 加入 Shift 状态，并为 `TextEdit` 加入选区锚点跟踪。后续无 Shift 的移动和编辑会在下一次扩展前重置锚点。
- 为 `TextEdit` 加入鼠标按下、移动、释放和捕获丢失处理。生命周期测试调整控件尺寸，拖过 ASCII 文本并验证完整码点范围。
- 为长文本加入内部水平偏移量。DirectWrite 布局使用宽的单行表面，文字区域负责裁剪平移后的绘制，当前插入点驱动偏移修正。
- 让鼠标命中测试和拖动更新复用同一偏移量。生命周期测试把插入点放到长文本末尾，验证右侧点击仍停在末尾，再把指针拖出左侧后回到边界以选中完整值。
- 在 `TextEdit` 公开接口中加入 `undo()` 和 `redo()`。历史请求复用已有的所属线程队列，同时恢复已提交值和选区。
- 为文本替换、键盘删除、组合提交、剪切和粘贴加入本地历史快照。新的值变化会清除重做分支，历史为空返回 `INVALID_STATE`，历史分配失败时仍接受编辑但可能没有对应记录。
- 为控件契约加入 `KeyEvent::control`。Windows 后端在所属 UI 线程读取 Control，TextEdit 把 Ctrl+Z 和 Ctrl+Y 映射到与公开方法相同的历史操作。
- 扩展 `text_edit.lifecycle`，验证公开撤销和重做、键盘重做，以及每次操作后的值恢复。
- 加入 `text_edit.button_connection`。它用有类型的 `TextEdit&` 派生按钮，把两个控件挂到同一窗口，通过 Space 激活按钮，并验证回调在所属 UI 线程读取编辑框。
- 加入 `view_ferry_text_edit_button_demo`，用小型应用展示同样的有类型组合方式。
- 加入 `button.shutdown_callback`。它从按钮回调中请求关闭活动窗口，验证请求安全地返回 `INVALID_STATE`，再正常析构运行时。
- 在 Button 双语接口页记录活动回调期间的关闭边界。
- 在中英文设计稿中加入观察契约。它把用户动作和动作产生的属性变化分开，排除指针与 HWND，并要求订阅期间使用完整快照和连续版本。
- 加入 `observation` 模块，提供 `ObservationHost` 和 `ObservationReplica`。支持挂载和子树移除、属性变化、动作记录、快照替换、重复版本抑制和版本缺口检测。
- 加入 `observation.model` 和公开头文件测试。模型测试覆盖树关系、属性与动作顺序、旧更新、缺失版本，以及通过新快照恢复。
- 在源码树和根 README 中登记该模块。实现暂时独立于 Win32、Direct2D、网络和控件回调。
- 为 `Control` 加入 `observation_type()`，默认类型为 `control`，内置 Button 和 TextEdit 分别报告 `button` 与 `text_edit`。
- 为 `ObservationHost` 加入 `changes_since()`，保留进程内变化历史并拒绝大于当前版本的查询。
- 把 `MainWindows::attach()`、`detach()` 接到 `ObservationHost`。成功挂载在该运行时内获得稳定身份，显式卸载和顶级窗口销毁都会解除观察绑定。
- 加入 `MainWindows::observation_snapshot()` 和 `observation_changes()` 公开查询。它们复用现有串行 UI 命令路径，失败时保持输出不变。
- 加入 `main_windows.observation_attachment`，覆盖空快照、逻辑类型、新增／移除版本、重新挂载获得新身份，以及 `close()` 触发的移除。
- 用中英文补齐模块、Control、MainWindows 和设计文档，并在路线图中勾选关闭路径和控件身份工作。
- 为已挂载控件加入主机属性发布钩子。位置、尺寸、可见性和启用状态分别发布 `x`、`y`、`width`、`height`、`visible` 和 `enabled`。
- 在成功挂载后立即初始化这六个属性，使快照能描述当前基础控件状态。
- 扩展 `main_windows.observation_attachment`，重放初始和后续属性变化，并验证重新挂载仍获得新身份。
- 记录当前可共享属性集合，把文本值、动作和多窗口身份分配保留为独立后续工作。
- 加入内部 Backend 发布辅助方法和挂载通知钩子，让内置控件可以发布自己的状态，同时不把主机指针暴露到公开头文件。
- 在挂载时，以及公开写入、键盘编辑、剪贴板编辑、输入法提交和撤销或重做之后发布 Button 标签和 TextEdit 已提交值。组合输入预览只影响呈现。
- 加入 `main_windows.observation_control_values`，覆盖两个内置控件的初始值、逻辑类型、有序版本和后续更新。
- 当初始属性发布失败时回滚原生挂载和观察绑定，避免失败的 attach 留下仍存活的子窗口。
- 用中英文更新 MainWindows、Button、TextEdit 和设计文档。
- 加入从 Control Backend 到 MainWindows 观察模型的内部动作发布辅助方法。
- 在鼠标或键盘 Button 激活完成后、调用 `on_click()` 之前发布 `click`。
- 加入 `main_windows.observation_actions`，验证动作身份、顺序、回调执行以及回调产生的文本版本。
- 用中英文更新 Button、MainWindows 和设计文档。
- 加入 `ObservationHost::subscribe()`，复制基线快照和游标，不暴露中间版本。
- 在所属 UI 命令路径上加入 `MainWindows::observation_subscribe()`。
- 扩展观察模型和动作测试，在捕获游标之后应用变化，并验证副本版本连续推进。
- 用中英文记录交接契约和历史保留边界。
- 加入 `observation.payload_sizes`，计算并断言当前逻辑字节数。
- 在临时统计模型下记录一个 Button 基线快照 153 字节、`text=Save now` 属性变化 37 字节和 `click` 动作 26 字节。
- 加入双语测量说明，明确排除传输封装、压缩、加密、校验和协议版本字段。
- 定义包含 Magic、版本、类型、标志、载荷长度、窗口身份和版本的 28 字节小端序帧头。
- 定义 UTF-8 长度前缀载荷、快照和变化布局、16 MiB 默认单帧上限以及格式错误拒绝规则。
- 把压缩、认证、加密、传输复用和会话权限留在逻辑观察模块之外。
- 在中英文观察和设计文档中加入协议说明链接。
- 加入 `<view_ferry/observation_wire.hpp>`，提供固定帧头常量、帧类型和头部元数据。
- 加入 `observation_wire_decode_header()` 与 `observation_wire_validate_frame()`，失败时保持输出不变。
- 加入 `observation.wire`，覆盖有效帧、保留标志、截断、错误 Magic、载荷上限和版本处理。
- 空初始快照保留版本零合法，同时拒绝根窗口身份。
- 加入快照和变化载荷解码器，校验 UTF-8、字段边界、身份，并在失败时保持输出不变。
- 扩展 `observation.wire`，覆盖一个控件的快照和 click 动作变化。
- 加入有界快照和变化编码器，校验 UTF-8、身份、必需字段和 16 MiB 载荷上限。
- 扩展 `observation.wire`，对快照和 click 动作执行编码后解码往返。
- 为 ObservationHost 加入进程内原子窗口身份分配器。
- 在 `snapshot()` 和 `subscribe()` 结果中发布分配得到的身份。
- 扩展 `observation.model`，构造两个主机并验证窗口身份不同。
- 更新 MainWindows 和设计文档，移除默认窗口身份限制的描述。
- 加入 `ObservationChange::window`，由每个 ObservationHost 变化自动填写。
- 在 `ObservationReplica` 接收变化前加入来源窗口校验，覆盖本地控件身份重新使用时的旧控件问题。
- 在线路变化解码中保留窗口身份，并在变化编码时校验它。
- 扩展 `observation.model`，加入第二个主机和跨窗口旧变化拒绝检查。
- 加入 `main_windows.observation_replacement`，移除一个 Button、挂载另一个 Button，丢弃动作版本，通过新快照恢复，并拒绝旧 Button 对新身份的动作。
- 在两份路线图中勾选 Stage 3 最后的替换和恢复验收项。
- 加入 `attach(Control&, Control&)`，同时保留直接挂载到顶级窗口的接口。
- 在所属 UI 线程上加入父级身份路由和原生子窗口父子关系。
- 父控件未挂载或属于另一个 MainWindows 实例时拒绝嵌套挂载。
- 仍有子控件挂载时拒绝卸载父控件。
- 加入 `main_windows.nested_controls`，覆盖挂载顺序、观察层级、父级卸载保护和控件复用。
- 用中英文更新 MainWindows 和设计文档。

- 增加 `MainWindows::set_layout(Control&, const LayoutConstraints&)`，并同步更新公共后端和不支持平台后端。
- 增加 UI 线程命令，根控件使用顶级窗口客户区，嵌套控件使用原生父窗口客户区。
- 复用 `Backend::set_size()` 和 `Backend::set_position()`，因此布局更新继续发布已有几何属性和观察记录。
- 扩展 `main_windows.nested_controls`，验证根控件固定布局、嵌套控件终点锚定布局以及最终位置和尺寸。
- 在每个观察绑定中保存成功的布局约束，并加入根控件和嵌套控件的父级感知重排。
- 为控件主机加入尺寸变化回调，使嵌套父控件的原生客户区变化可以重新排布子控件。
- 自动重排复用现有几何属性发布路径，因此 `x`、`y`、`width` 和 `height` 的变化仍可观察。
- 扩展 `main_windows.nested_controls`，调整顶级窗口尺寸，验证百分比根布局和终点锚定子控件会自动移动。
- 在公共后端和不支持平台后端加入 `MainWindows::clear_layout(Control&)`。
- 加入 UI 线程命令，只删除保存的约束而保留当前原生矩形。
- 扩展 `main_windows.nested_controls`，清除百分比布局，手动设置尺寸，再调整顶级窗口并验证手动尺寸保持不变。
- 在公共后端和不支持平台后端加入 `MainWindows::relayout()`。
- 为显式重排加入确定性的全绑定遍历。嵌套挂载必须先有父控件，因此挂载顺序天然保证父控件先于后代。
- 显式遍历期间抑制重复的嵌套尺寸回调。原生尺寸变化触发的自动重排仍会递归处理后代。
- 扩展 `main_windows.nested_controls`，让受约束子控件在父控件缩小时解析失败，验证 `relayout()` 返回 `INVALID_ARGUMENT` 且保持子控件原尺寸。
- 扩展 `main_windows.nested_controls`，加入两个根兄弟控件。订阅基线后调整顶级窗口尺寸，验证第一个兄弟的属性版本早于第二个兄弟。
- 在总设计文档中加入双语布局契约，连接与平台无关的解析器、`set_layout()`、自动重排、`clear_layout()`、`relayout()` 和未来的快照重建。
- 扩展 `main_windows.nested_controls`，先手动修改兄弟控件，再执行 `relayout()`，并在重新订阅后验证观察变化包含恢复后的宽度。

## 验证结果

本次检查环境如下：

- 操作系统 — Windows 和 WSL2 下的 Ubuntu 24.04
- 构建预设 — `debug`、`release`、`linux-debug` 和 `linux-release`
- 构建器 — Ninja
- 结果 — Windows Debug 和 Release 预设各有 35 个测试，全部通过。Linux
  Debug 和 Release 预设各有 18 个测试，全部通过。
- 命令 — `cmake --build --preset debug --parallel 4`、
  `ctest --preset debug --output-on-failure` 及对应的 `release` 命令，
  以及 WSL 中的 `cmake --build build/linux-debug --parallel 4`、
  `ctest --test-dir build/linux-debug --output-on-failure`，再对
  `build/linux-release` 重复同样命令。还直接运行了 Windows Debug 和 Linux
  Debug 的夹具可执行文件，并输出文档中的尺寸。

检查覆盖当前注册的 drawing、layout、control、main_windows、button、observation 和 C++11/C++17 工具链测试。交互式示例、跨平台行为和未来的远程功能仍未验证。


## 已知限制

- 首个版本仍然聚焦本地 Windows GUI 库。
- 双窗口、重复生命周期、用户关闭、关闭通知、创建失败和放置自动检查已经存在。交互式示例已经完成构建，但手动窗口观察仍待记录。
- 压力测试记录了进程资源变化，但还没有区分运行时一次性分配和持续增长，也没有设定资源预算。
- 当前覆盖的是窗口类注册失败。原生窗口分配失败和线程启动失败还需要独立的注入点或系统级测试。
- 几何测试运行在主 Win32 后端和当前显示器拓扑上。DPI 感知选择和跨会话恢复位置仍待处理。
- 当前顶级窗口提供标题、基础位置／尺寸访问、原生关闭通知和当前虚拟桌面放置，TextEdit 提供逻辑文本值、基础 Windows 文本呈现、最小键盘编辑、焦点光标呈现、视觉选区、水平滚动、撤销和重做、Windows 剪贴板命令和基础 IME 组合。候选窗口定位、IME 属性、DPI 行为、字体度量、历史上限和位置恢复仍待处理。
- 完整布局、远程状态同步、远程操作和 agent 接入仍在路线图中。基础父子挂载、快照交接、进程内窗口身份、跨窗口隔离和替换恢复已经可用。当前字节数只是规划测量，不构成线路兼容承诺。
- 观察历史在运行时生命周期内无限保留。所有控件都会发布几何和启用状态，内置 Button 与 TextEdit 还会发布已提交文本。用户动作还不会自动发布到观察流。
- 非 Windows 后端明确保持不支持。冒烟测试覆盖错误返回和输出保护，不覆盖原生窗口行为。
- 当前绘制测试还没有比较两个独立绘制器。Direct2D 路径呈现 CPU 生成的 BGRA 画布，因此在增加第二个绘制器并运行共享场景前，多绘制器路线项不能标记完成。
- 观察会话目前只有协议文档，没有套接字、握手实现、操作通道、认证或能力注册表。
- 会话决定模型本身不会读取 `ObservationHost`，也不会保存历史。传输层或主机适配器必须准确提供当前版本和最早保留变化版本。
- 能力评估目前只是内存映射，不会绘制不支持占位符，也不会传输能力列表。
- 本工作单元没有测试过的编译器或平台不作兼容性承诺。

- 保存的布局策略属于当前挂载关系。控件卸载后重新挂载时不会带回布局策略。
- 自动重排复用现有的尺寸更新和位置更新两个后端操作。第二步失败时可能留下部分几何更新，当前也没有单独的布局错误事件。
- 原生尺寸变化触发的自动重排失败仍不会返回给调用方。`relayout()` 提供同步错误结果，可用于显式重试或检查。
- 当前顺序契约沿用挂载顺序，暂时没有独立的优先级或 Z 顺序策略。
- 设计文档把布局值记录为未来可共享字段，但当前观察快照还不会发布布局约束。现阶段观察流仍只发布解析后的几何属性。
- 该测试只观察解析后的几何属性，没有把布局约束加入快照或线路帧。
- 在公开头文件测试中加入新布局控制方法的静态断言。现有 C++11 和 C++17 消费方测试覆盖同一套 include 表面。
- 在两份根入口模块列表中加入 `layout`，并在入门代码中加入 `#include <view_ferry/layout.hpp>`。
- 增加 `main_windows.unsupported` 非 Windows 冒烟测试。它检查完整的公开
  `MainWindows` 操作表面、失败时输出参数保持不变、空生命周期状态以及约定的不支持错误码，
  不创建原生资源。
- 增加 `linux-debug` 和 `linux-release` 配置、构建和测试预设。
- 为 `TextEdit` 增加非 Windows 鼠标处理空实现，使没有原生输入后端时便携目标仍能正常链接。
- 用中英文在根页面、贡献指南和 MainWindows 页面记录 Linux 或 WSL 验证路径。
- 为绘制参考回归、有限差异视觉场景和 Win32 Direct2D 原生呈现增加 CTest 标签。
- 增加双语视觉验收页面，定义当前场景，区分 CPU 精确字节和有限视觉比较，并说明仓库目前只有一个绘制器。
- 增加双语 `docs/protocol/observation_session.md` 文档。它围绕 `SNAPSHOT` 和 `CHANGE` 定义与传输无关的主机／观察者握手、首个只读角色、重连选择和未知控件占位符。
- 从设计文档和 observation 模块页链接会话边界，并在第四阶段计划中记录为首个完成项。
- 增加公开的 `observation_session.hpp` 模型和实现。它根据观察者 hello 和主机版本状态选择 `SNAPSHOT`、`CHANGES` 或 `REJECTED`，不依赖传输层。
- 增加 `observation.session` 测试，覆盖新观察者、保留历史、历史缺口、窗口变化、协议不匹配、窗口不可用、无效版本和错误主机状态。失败时结果对象保持不变。
- 增加 `observation_session_evaluate_controls()` 和 `ObservationSessionControlSupport`。它根据观察者已知类型为快照中的每个控件身份生成支持标记，同时不修改快照的原始类型和属性。
- 扩展 `observation.session`，覆盖支持与未知控件类型，并验证无效控件输入时支持结果保持不变。
- 通过线路编码器扩展会话夹具。包含两个控件的快照为 114 字节，一次属性变化为 50 字节，均包含 28 字节帧头。
- 增加 `observation.session_replay`。它挂载控件，捕获基线快照和订阅游标，发布两次连续文本变化，再把结果应用到观察者副本。
- 验证跳过第一次变化的副本会以 `INVALID_STATE` 拒绝后续版本，保留最后一个有效版本，并通过主机新快照恢复。
- 把重放夹具登记到 observation 模块的 CTest 列表。Windows Debug 和 Linux Debug 的定向测试均通过。
- 增加 `ObservationSessionAccessPolicy` 和 `observation_session_filter_snapshot()`。共享默认关闭，共享打开且选择为空时共享全部控件，选择子控件时自动带上祖先以保持树有效。
- 增加 `ObservationSessionClientRole` 和只读操作权限判断。它只记录未来的授权决定，没有加入操作通道，也不会执行业务回调。
- 增加 `observation.session_access`，覆盖关闭共享、选择子控件、共享全部控件、非法和重复选择、输出保持以及角色权限。
- 用中英文更新 observation API 和协议页面，明确该策略是进程内边界。
- 增加 `observation_session_filter_changes()`，对连续批次应用同一策略，并在失败时保持输出不变。
- 隐藏变化返回 `INVALID_STATE`，不会被静默丢弃。调用方必须发送新的过滤快照后才能继续。
- 增加定向覆盖，验证一次可见属性变化、随后隐藏变化、拒绝后的输出保持以及关闭共享时的批次。
- Windows Debug 和 Linux Debug 的定向测试通过。
- 增加 `observation_session_subscribe()`。它使用现有订阅操作同时捕获主机快照和游标，过滤成功后才发布两个输出。
- 扩展 `observation.session_access`，使用带父控件和选中子控件的主机，验证过滤订阅保留祖先并返回主机版本。
- 增加 `ObservationSessionActionRequest`、`ObservationSessionActionRejection` 和 `observation_session_decide_action()`。
  该决定只接受可见的 controller 请求，不调用业务回调。
- 扩展 `observation.session_access`，覆盖只读拒绝、controller 接受、不可见目标拒绝和窗口不可用拒绝。
- 增加 `observation_session_execute_action()`。它获取主机新快照，只有校验通过才记录 `ACTION` 变化，
  被拒绝请求保持主机版本不变。
- 扩展 `observation.session_access`，验证获准操作按调用次序记录，以及只读和不可见目标请求不会改变版本或输出。
- 增加 `ObservationActionHandler` 和 `observation_session_notify_action()`。主机记录 `ACTION` 变化后才通知 handler，
  无效变化类型在 handler 运行前拒绝，handler 错误返回给调用方且不改写观察状态。
- 扩展 `observation.session_access`，加入记录 handler、无效变化校验和 handler 错误覆盖。
- 为操作请求增加 `expected_revision` 和 `STALE_STATE` 拒绝原因。执行适配器会在记录动作前与主机新快照比较。
- 扩展 `observation.session_access`，验证过期请求不会改变主机版本、动作输出或回调路径。
- 增加 `ObservationSessionActionDispatchResult` 和带三个参数的
  `observation_session_notify_action()` 重载，报告 handler 是否被调用并保存回调 `ErrorCode`。
- 保留两个参数的通知接口，并让它复用带结果的重载。
- 扩展 `observation.session_access`，覆盖成功交接、回调失败、已提交动作保持不变，以及无效变化时 dispatch 输出保持不变。
- 用英文和简体中文更新观察模块文档和会话协议文档，路线图也记录回调结果报告已经完成。
- 定向 Debug 检查通过 `observation.session_access`。
- Windows Debug 完整注册测试通过 30/30。
- Windows Release 完整注册测试通过 30/30。
- Linux Debug 通过 WSL 使用已有的 `/mnt/d/project/ViewFerry` 构建路径，完整测试通过 13/13。
- Linux Release 通过 WSL 使用已有的 `/mnt/d/project/ViewFerry` 构建路径，完整测试通过 13/13。
- 无效变化类型仍会在 handler 运行前拒绝。handler 返回 `INVALID_STATE` 时报告该错误并令
  `invoked == true`，已提交的 `ObservationChange` 保持不变。
- 在 `observation.session_access` 增加重复通知断言。同一个已提交变化会再次调用 handler，
  并报告新的 dispatch 结果。
- 在双语模块文档和会话协议文档中说明调用方按观察窗口和版本去重。
- 路线图把已经实现的共享开关和可见控件策略标记为完成。
- Windows Debug 修改后完整注册测试通过 30/30。
- Windows Release 修改后完整注册测试通过 30/30。
- Linux Debug 修改后完整注册测试通过 13/13。
- Linux Release 修改后完整注册测试通过 13/13。
- 在 `observation.session_access` 增加交接次序断言。先记录 `ACTION`，再让主机发生变化，
  验证通知交付原动作版本和动作值，不会重新获取主机快照或推进主机版本。
- 在双语模块文档和会话协议文档中说明已记录变化边界。
- Windows Debug、Windows Release、Linux Debug 和 Linux Release 定向检查均通过。
- Windows Debug 修改后完整测试通过 30/30。
- Windows Release 修改后完整测试通过 30/30。
- Linux Debug 修改后完整测试通过 13/13。
- Linux Release 修改后完整测试通过 13/13。
- 给 `ObservationHost::Impl` 增加内部互斥量，保护挂载、移除、属性更新、动作记录、订阅、历史读取、快照和版本读取。
- 增加 `observation.thread_safety`，使用四个写线程和一个读线程，验证每次属性更新获得唯一连续版本，
  最终快照和历史包含全部更新。
- 记录主机按单次操作提供的线程安全保证和独立的对象生命周期要求。`ObservationReplica` 仍不承诺跨线程访问。
- 第一次读线程断言被修正，因为 `snapshot()` 和 `changes_since()` 是独立操作，可能合法地观察到不同瞬间；
  最终测试分别验证每个结果自身的一致性。
- Windows Debug 完整注册测试通过 31/31。
- Windows Release 完整注册测试通过 31/31。
- Linux Debug 完整注册测试通过 14/14。
- Linux Release 完整注册测试通过 14/14。
- 增加 `ObservationHost::record_action_if_revision()`，把预期版本校验和动作追加放在一个原子操作中。
- 让 `observation_session_execute_action()` 使用受保护的追加操作，并把并发版本不匹配转换为结构化的
  `STALE_STATE` 决定，同时不修改调用方的动作输出。
- 增加 `observation.session_concurrency`，让两个同时携带同一预期版本的 controller 请求竞争。
  恰好一个提交动作，另一个得到 `STALE_STATE`，历史只推进一次。
- 用双语观察文档和会话协议文档说明原子版本边界。
- Windows Debug 完整注册测试通过 32/32。
- Windows Release 完整注册测试通过 32/32。
- Linux Debug 完整注册测试通过 15/15。
- Linux Release 完整注册测试通过 15/15。
- 给 `ObservationReplica::Impl` 增加内部互斥量，保护 `apply_snapshot()`、`apply_change()`、`snapshot()` 和 `revision()`。
- 增加 `observation.replica_thread_safety`，使用一个有序重放写线程和一个并发读线程，验证快照单调以及最终属性状态完整。
- 用双语模块文档和路线图同步说明。副本变化仍必须按连续版本到达，因为缺口是协议错误，互斥量无法修复它。
- Windows Debug 完整注册测试通过 33/33。
- Windows Release 完整注册测试通过 33/33。
- Linux Debug 完整注册测试通过 16/16。
- Linux Release 完整注册测试通过 16/16。
- 增加 `observation.subscription_concurrency`，使用一个主机写线程和一个订阅线程，反复验证过滤结果保留父控件，
  且 `snapshot.revision == cursor`。
- 确认主机订阅在过滤前同时捕获源快照和游标，后续主机变化不会改写这份结果。
- Windows Debug 完整注册测试通过 34/34。
- Windows Release 完整注册测试通过 34/34。
- Linux Debug 完整注册测试通过 17/17。
- Linux Release 完整注册测试通过 17/17。
- 增加 `observation.bandwidth_fixture`，使用一个 `button` 控件和一个
  `text=Save` 属性。夹具编码初始快照，把属性改为 `Save now`，再读取固定帧头报告载荷尺寸。
- 最小快照为 50 字节载荷、78 字节完整帧。属性变化为 29 字节载荷、57 字节完整帧。
  28 字节的 ViewFerry 帧头只计入完整帧这一列。
- 保留原有逻辑统计测试，作为状态形状基线。两份测试都不测量 TCP、TLS、压缩、校验和、握手或其他网络实现开销。
- 增加双语测量文档，并从观察模块页面建立链接。
- 本单元只测量有效的确定性帧。无效输入路径仍由 `observation.wire` 覆盖。
- 扩展夹具，连续应用 `text=State 00` 到 `text=State 07` 八次更新。每次变化仍是 29 字节载荷和 57 字节完整帧，
  合计分别为 232 字节和 456 字节。
- 文档说明该序列是字节数回归，不是吞吐率结论。
- 增加真实的 `subscribe()` 和 `changes_since(cursor)` 交接路径，使用不同的窗口身份和控件身份，
  捕获基线游标、应用三次更新、取回保留变化并编码每条记录。
- 交接记录 50 字节快照载荷和 87 字节变化载荷，载荷合计 137 字节。完整帧为 78 加 171，合计 249 字节。
- 第一次定向运行发现错误地把控件身份当成线路窗口身份。现在改用订阅快照中的窗口身份，跨身份路径已通过。
- 增加两条会话决定重连结果。保留游标覆盖时选择 `CHANGES`，为 87 字节载荷和 171 字节完整帧；
  游标超出保留边界时选择 `SNAPSHOT`，当前 `State 02` 值为 54 字节载荷和 82 字节完整帧。
- 用新快照替代三条变化时，重连比较合计 141 字节载荷和 253 字节完整帧。首次交接仍单独记录为 137 和 249 字节。
- 第一次快照尺寸预期是在观察到更长的 `State 02` 后修正的，最终夹具和文档都记录 54/82。
- 增加恰好位于 `first_retained_revision - 1` 的游标、保留范围之外的第一个游标、不支持的协议版本和不可用窗口断言。
  被拒绝的决定不会编码帧。
- Windows Debug 完整注册测试通过 35/35。
- Windows Release 完整注册测试通过 35/35。
- Linux Debug 完整注册测试通过 18/18。
- Linux Release 完整注册测试通过 18/18。
- 增加 `ObservationHost::snapshot_at()`，通过重放保留的逻辑变化日志重建快照。未来版本会被拒绝且不改写输出快照。
- 增加带访问策略的 `ObservationTransportPublisher::prepare()` 重载。共享关闭时发送空快照，选择控件时根据观察者历史基线过滤变化。
- 隐藏版本现在触发过滤快照回退，不会产生版本缺口。传输测试覆盖选中控件、隐藏控件和关闭共享路径。
- Windows Debug 完整注册测试通过 36/36。
- Windows Release 完整注册测试通过 36/36。
- Linux Debug 完整注册测试通过 19/19。
- Linux Release 完整注册测试通过 19/19。
- 增加 `ObservationTransportMetrics` 和 `metrics()`，统计已交付帧和字节、重试次数以及被拒绝批次。
- 扩展 `observation.transport`，检查成功交付、sink 失败和无效批次拒绝后的统计。
- metrics 修改后的 Windows Debug 传输定向测试通过。
- 前一次完整运行的 Windows Debug 通过 36/36。
- 前一次完整运行的 Windows Release 通过 36/36。
- 前一次完整运行的 Linux Debug 通过 19/19。
- 前一次完整运行的 Linux Release 通过 19/19。
- 增加公开的帧数和完整帧字节数批次上限。
- `begin()` 在帧校验和复制前检查两个上限。传输测试覆盖超出帧数的批次，并验证拒绝后连接仍保持 live。
- Windows Debug 完整注册测试通过 36/36。
- Windows Release 完整注册测试通过 36/36。
- Linux Debug 完整注册测试通过 19/19。
- Linux Release 完整注册测试通过 19/19。
- 增加 `ObservationTransportSendResult` 和 `ObservationTransportSendStatus`。sink 失败返回 `RETRY_SAME_FRAME` 与待发送数量，新连接或已关闭连接返回 `RECONNECT_REQUIRED`。
- 保留原有 `ErrorCode` 和布尔完成状态重载，调用方不需要诊断时仍可使用。
- 扩展 `observation.transport`，断言两种失败分类。
- Windows Debug 完整注册测试通过 36/36。
- Windows Release 完整注册测试通过 36/36。
- Linux Debug 完整注册测试通过 19/19。
- Linux Release 完整注册测试通过 19/19。
- 增加 `ObservationTransportConnection::make_resume_hello()`，根据选定窗口和单调递增的最高确认版本生成 hello。
- 扩展 `observation.transport`，在批次确认后重连，并验证已确认的变化不会再次被请求。
- Windows Debug 完整注册测试通过 36/36。
- Windows Release 完整注册测试通过 36/36。
- Linux Debug 完整注册测试通过 19/19。
- Linux Release 完整注册测试通过 19/19。
- 增加 `ObservationTransportConnection`、`ObservationTransportBatch` 和
  `ObservationTransportSink`，作为与传输方式无关的帧交付接口。
- `begin()` 在复制批次前校验完整线协议帧、决定对应的帧类型、窗口身份和严格递增的修订号。
- `send_next()` 一次交付一帧。sink 失败时保留当前帧，成功交付后把 `SYNCHRONIZING` 推进为 `LIVE`。
- 增加 `observation.transport`，覆盖快照交付、空变化批次、sink 失败重试、确认版本单调性、无效批次和关闭连接行为。
- Windows Debug 完整注册测试通过 36/36。
- Windows Release 完整注册测试通过 36/36。
- Linux Debug 完整注册测试通过 19/19。
- Linux Release 完整注册测试通过 19/19。
- 增加 `ObservationHost::snapshot_and_changes_since()`，无效版本和分配失败时保持输出不变。
- 发布者改用成对的主机交接，不再用两次独立读取，因此正常的主机更新不会产生错误的重试结果。
- 扩展 `observation.transport`，增加写线程和重复成对读取。每次返回的历史批次都以对应快照版本结束。
- Windows Debug 完整注册测试通过 36/36。
- Windows Release 完整注册测试通过 36/36。
- Linux Debug 完整注册测试通过 19/19。
- Linux Release 完整注册测试通过 19/19。
- 增加 `ObservationTransportPublisher::prepare()`，捕获主机状态、运行会话决定，并编码快照或保留变化。
- 准备变化时会在收集历史后再次读取主机快照。并发版本或窗口变化返回 `INVALID_STATE`，不替换调用方的批次和决定输出。
- 扩展 `observation.transport`，交付发布者产生的批次，覆盖空的保留变化批次，并验证未来游标的结构化拒绝。
- Windows Debug 完整注册测试通过 36/36。
- Windows Release 完整注册测试通过 36/36。
- Linux Debug 完整注册测试通过 19/19。
- Linux Release 完整注册测试通过 19/19。
- 增加 `docs/protocol/observation_transport.md` 及其中文翻译，定义连接状态、会话决定映射、帧顺序、失败处理、
  主机生命周期以及传输策略和主机版本权威之间的分离。
- 从观察模块双语页面链接适配层边界。没有加入生产传输代码或套接字依赖。
- Windows Debug 完整注册测试通过 35/35。
- Windows Release 完整注册测试通过 35/35。
- Linux Debug 完整注册测试通过 18/18。
- Linux Release 完整注册测试通过 18/18。
## 当前工作单元

W100 定义队列关闭线性化规则并复核生产者关闭竞争。

## 本单元已完成

- W89 使用 `Get-Date` 记录开始时间 `2026-12-19 23:36:42`。它在接受新的空
  变更批次时重置两个修订游标，并通过了定向传输测试。
- W90 使用 `Get-Date` 记录开始时间 `2026-12-19 23:42:53`，使确认只能推进到
  已交付版本，并增加了未交付版本测试。
- W91 使用 `Get-Date` 记录开始时间 `2026-12-19 23:44:59`，增加了
  `ObservationTransportAcknowledgeResult`，保留原有只返回错误码的接口，并通过
  定向测试。
- W92 使用 `Get-Date` 记录开始时间 `2026-12-19 23:53:55`，增加了非法 UTF-8
  发布者回归测试，并记录输出保留规则。
- W93 使用 `Get-Date` 记录开始时间 `2026-12-19 23:56:01`，限制发布者变化批次，
  并通过了 1,025 个变化的回归测试。
- W94 使用 `Get-Date` 记录开始时间 `2026-12-19 23:59:19`，增加批次摘要并通过正常
  和超限摘要测试。
- W95 使用 `Get-Date` 记录开始时间 `2026-12-20 00:01:34`，增加元数据层批次校验，
  并通过正常和超限校验测试。
- W96 使用 `Get-Date` 记录开始时间 `2026-12-20 00:04:31`，增加双帧完整交付回归，
  并通过完整 Windows 测试。
- W97 使用 `Get-Date` 记录开始时间 `2026-12-20 00:10:37`，增加有界队列 sink 和
  生产者消费者集成测试。
- W98 使用 `Get-Date` 记录开始时间 `2026-12-20 00:20:21`，增加队列消费者状态和
  输出保留测试。
- W99 使用 `Get-Date` 记录开始时间 `2026-12-20 00:23:41`。
- 增加一个生产者和一个消费者在八帧容量下处理 256 个有序单字节帧的测试。
- 生产者会重试容量压力，消费者会重试空队列，最终检查 FIFO 顺序和待处理字节数。
- Windows Debug 通过 36/36 个注册测试。
- Windows Release 通过 36/36 个注册测试。
- 定向 `observation.transport` 测试通过。
- 重建两个配置后，Windows Debug 通过 36/36，Windows Release 通过 36/36。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W116 使用 `Get-Date` 记录开始时间 `2026-12-20 01:11:22`。
- 增加明确的远程输入策略字段。焦点和文本编辑动作默认拒绝，本地 TextEdit 行为保持独立。
- 增加 `focus` 和 `set_text` 请求回归，确认它们不推进主机版本，也不调用回调。
- 在两种语言路线图中标记焦点和文本编辑策略项目已完成。
- Windows Debug 通过 38/38 个注册测试。
- Windows Release 通过 38/38 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W114 使用 `Get-Date` 记录开始时间 `2026-12-20 01:06:09`。
- 增加隐藏属性过滤和禁止动作策略字段。过滤快照与查询会移除隐藏属性，隐藏属性变化要求
  重新获取过滤快照，禁止的 controller 动作返回 `ACTION_NOT_ALLOWED`，不记录也不调用回调。
- 扩展 `observation.session_access` 覆盖隐藏查询、订阅、变化和禁止动作行为。
- 在两种语言路线图中标记隐藏字段和禁止动作项目已完成。
- Windows Debug 通过 38/38 个注册测试。
- Windows Release 通过 38/38 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- 在两种语言路线图中标记有限查询、动作和结果读取项目已完成。当前公开面是一个控件
  查询和一个结构化动作执行结果。
- W113 使用 `Get-Date` 记录开始时间 `2026-12-20 01:03:12`。
- 增加带 handler 的 `observation_session_execute_action()` 重载和
  `ObservationSessionActionResult`。结果合并决定、已记录变化、recorded 标志、回调调用
  和回调错误，回调失败时仍保持已提交状态。
- 增加接受、回调失败和只读拒绝覆盖。
- Windows Debug 通过 38/38 个注册测试。
- Windows Release 通过 38/38 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W112 使用 `Get-Date` 记录开始时间 `2026-12-20 01:01:14`。
- 增加 `observation_session_query_control()` 有界查询结果。它返回一个逻辑控件已发布的
  类型和属性，复用连接状态校验，并保证关闭连接、窗口缺失或目标缺失时不改变主机。
- 在 `observation.session_access` 中增加查询覆盖。
- Windows Debug 通过 38/38 个注册测试。
- Windows Release 通过 38/38 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W111 使用 `Get-Date` 记录开始时间 `2026-12-20 00:59:35`。
- 为动作请求增加 `ObservationSessionConnectionState` 和 `CONNECTION_CLOSED` 拒绝结果。
  关闭连接的请求会保持 change 输出不变，也不会推进主机修订号。
- 在 `observation.session_access` 中增加断连请求回归测试。
- Windows Debug 通过 38/38 个注册测试。
- Windows Release 通过 38/38 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W110 使用 `Get-Date` 记录开始时间 `2026-12-20 00:58:28`。
- 在中英文测量页记录了五个传输标签的一次 Windows Debug 样本：初次连接 13 微秒、
  1,000 次空闲调用 5 微秒、单行编辑 4 微秒、32 次进度更新 131 微秒、重连 2 微秒。
  这些只是本地样本。
- Windows Debug 通过 38/38 个注册测试。
- Windows Release 通过 38/38 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W109 使用 `Get-Date` 记录开始时间 `2026-12-20 00:54:45`。
- 增加 `observation.transport_measurements`，分别测量初次连接、空闲调用、单行编辑、连续
  进度和重连，不设置性能阈值，也不作网络结论。
- 在两种语言路线图中标记传输测量项目已完成。
- Windows Debug 通过 38/38 个注册测试。
- Windows Release 通过 38/38 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W108 使用 `Get-Date` 记录开始时间 `2026-12-20 00:52:02`。
- 增加分离目标动作回归测试。主机移除控件后，使用当前修订号的请求返回
  `TARGET_UNAVAILABLE`，调用方的 change 输出保持不变，主机修订号也不改变。
- Windows Debug 通过 37/37 个注册测试。
- Windows Release 通过 37/37 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W107 使用 `Get-Date` 记录开始时间 `2026-12-20 00:50:47`。
- 将 `observation.session_concurrency` 从两个竞争 controller 扩展到 32 个并发请求。
  其中只有一个动作按主机版本被接受，其余 31 个返回陈旧状态拒绝，保留历史中只有一条
  按主机顺序记录的动作。
- 在两种语言路线图中标记目标有效性、可用状态、权限和并发顺序项目已完成。
- Windows Debug 通过 37/37 个注册测试。
- Windows Release 通过 37/37 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W106 使用 `Get-Date` 记录开始时间 `2026-12-20 00:48:18`。
- 增加 `observation.transport_header_client` C++11 程序。它只包含传输头文件，构造批次
  和队列，并完成一次零字节队列取帧。
- Windows Debug 通过 37/37 个注册测试。
- Windows Release 通过 37/37 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W105 使用 `Get-Date` 记录开始时间 `2026-12-20 00:46:55`。
- 将公开头文件探针改为只包含 `<view_ferry/observation_transport.hpp>`，证明传输头文件
  对公开的观察、会话、线路、批次、队列和连接声明是自包含的。
- Windows Debug 通过 36/36 个注册测试。
- Windows Release 通过 36/36 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W104 使用 `Get-Date` 记录开始时间 `2026-12-20 00:45:32`。
- 将队列取帧状态枚举和结果结构移动到队列类之前，移除带 elaborated type 的前置声明，
  并扩展公开头文件探针，在 C++11 下直接命名这两个队列诊断类型。
- Windows Debug 通过 36/36 个注册测试。
- Windows Release 通过 36/36 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W103 使用 `Get-Date` 记录开始时间 `2026-12-20 00:44:26`。
- 增加零字节队列覆盖。空帧可以使用空指针提交，仍占用一个帧槽位但不消耗字节预算，
  已接受的空帧在关闭后保持 FIFO 顺序并可排空，之后才报告 `CLOSED`。
- Windows Debug 通过 36/36 个注册测试。
- Windows Release 通过 36/36 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W102 使用 `Get-Date` 记录开始时间 `2026-12-20 00:42:05`。
- 增加有界队列压力回归测试。测试确认队列已满时返回 `RETRY_SAME_FRAME`，连接保留待
  发送帧并增加重试计数，消费者移除第一帧释放容量后可以按顺序恢复交付。
- Windows Debug 通过 36/36 个注册测试。
- Windows Release 通过 36/36 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W101 使用 `Get-Date` 记录开始时间 `2026-12-20 00:39:35`。
- 增加关闭 sink 的连接层回归测试。测试确认已接受的帧仍留在关闭队列中，
  `send_next()` 返回 `RETRY_SAME_FRAME` 且不推进连接游标，替换 sink 后可以继续交付
  同一帧和剩余帧。
- Windows Debug 通过 36/36 个注册测试。
- Windows Release 通过 36/36 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。
- W100 使用 `Get-Date` 记录开始时间 `2026-12-20 00:36:48`。
- `ObservationTransportQueueSink::close()` 现在保留关闭前已经接受的帧，消费者可以
  继续排空。关闭后按互斥量顺序处理的提交返回 `INVALID_STATE`。
- 增加 128 次同步生产者与关闭者竞争测试。每次都检查互斥量顺序产生的两种合法结果，
  即保留一个已接受帧，或者拒绝一次提交，并检查队列只有排空后才报告 `CLOSED`。
- Windows Debug 通过 36/36 个注册测试。
- Windows Release 通过 36/36 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。

 - W115 使用 `Get-Date` 记录开始时间 `2026-12-20 01:08:47`。
 - 增加 `ObservationSessionControlRenderKind`。能力评估会把已识别控件标记为 `NATIVE`，把
   未知控件标记为 `UNSUPPORTED_PLACEHOLDER`，同时保留逻辑身份、类型和按策略过滤后的属性。
 - 在两种语言路线图中标记已识别控件和 unsupported 控件项目已完成。
 - Windows Debug 通过 38/38 个注册测试。
 - Windows Release 通过 38/38 个注册测试。
 - 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
   `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。

- W117 使用 `Get-Date` 记录开始时间 `2026-12-20 01:12:52`。
- 增加 `ObservationSessionHostLifecycleState` 和 `HOST_CLOSED`。关闭主机请求会在读取主机
  快照前被拒绝，不记录动作，也不调用回调。
- 增加主机关停动作覆盖，并在两种语言路线图中标记第五阶段动作生命周期项目已完成。
- Windows Debug 通过 38/38 个注册测试。
- Windows Release 通过 38/38 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。

- W118 使用 `Get-Date` 记录开始时间 `2026-12-20 01:17:35`。
- 增加 Windows 专用 `drawing.d2d1` 测试。它通过独立的
  `ID2D1DCRenderTarget` 渲染共享圆角几何和裁剪场景，检查 BGRA 颜色、未触碰透明像素、
  边缘 alpha 和 DirectWrite 文字度量，并把 HWND 呈现保持为独立测试。
- 在两种语言路线图中标记多渲染器视觉场景项目已完成。
- Windows Debug 通过 39/39 个注册测试。
- Windows Release 通过 39/39 个注册测试。
- 缓存的 Linux 测试预设仍指向当前 Windows shell 不可访问的
  `/mnt/d/project/ViewFerry`，因此 19 个 Linux 测试没有实际执行。

## 下一工作单元

完成[发布前实机检查](../measurements/zh/desktop_sdk.md#发布前的实机检查)。在不同缩放屏幕上记录真实捕获和拉伸间隔，在两台物理设备上验证任务站的授权与断线恢复。记录完成前保持开发分支，不创建发布标签。

## 工作单元流程

1. 从上面记录的分支和提交开始。
2. 阅读本页、路线图以及本单元涉及的模块文档。
3. 只修改一个可观察行为或一项配套文档。
4. 先运行相关的小范围检查，准备完成时再运行完整测试集。
5. 提交聚焦的修改，并推送持续开发分支。
6. 用两种语言更新本页，写明结果、限制和唯一的下一工作项。
