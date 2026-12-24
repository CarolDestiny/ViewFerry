# Windows 首个发布候选审查

**简体中文** · [English](../windows_release_review.md)

> **修复进展**　[修复复验](windows_stabilization.md)记录了 `f66f870` 的结果。以下保留 [827cb13 审查时的原始记录](https://github.com/CarolDestiny/ViewFerry/blob/e5a010ea909ed9f2e0b20d77bf86bdc9f7806748/docs/measurements/zh/windows_release_review.md)，源码行号以当时的提交为准。

**首轮审查建议暂缓交付。** ComboBox 展开菜单时，工作线程发出的窗口请求可能一直等不到结果。安装版下载管理器出现了两个窗口都已关闭、进程仍未退出的情况。先修复这条消息路径，再明确应用可以在哪个时间点释放控件。

审查日期为 2026-12-24，基准为 [827cb13](https://github.com/CarolDestiny/ViewFerry/commit/827cb131c49f40e23fca5d3bf5beeec5427d1b16)。相对 `main` 的 `e040491` 共 187 个提交。本次抽查 Windows 运行时、公共接口与安装流程，实际操作了安装后的[控件展示厅](../../../examples/docs/zh/README.md)和[模拟下载管理器](../../../examples/docs/zh/settings_download_demo.md)。版本号、标签和兼容承诺均未确定。

## 开发规范

[代码规范](../../zh/coding_standards.md)要求已接受的同步请求在关窗期间也能完成或明确取消，借用资源的回调必须在资源释放前结束。

### S1 · 展开下拉菜单时，工作线程可能永远等不到结果

**阻断发布。Debug 和 Release 均已复现。**

1. 打开安装版下载管理器，保持队列为空。点 **+ New task**，聚焦 **Mirror**，按 F4 确认下拉菜单已展开。
2. 保持菜单打开，向管理器主窗口投递 `WM_CLOSE`。直接向目标窗口发消息可以避免点击其他区域提前收起菜单。
3. 等主窗口消失，取消菜单，再关闭剩余表单。5 秒后进程仍在运行，测试程序结束了自己创建的子进程。对照组只聚焦 Mirror，保持菜单收起，进程正常退出。

[表单析构函数](../../../examples/download_manager/add_dialog.cpp#L222)等待 `destruct()` 返回。[窗口调度器](../../../source/main_windows/src/win32_d2d1/main_windows_messages.cpp#L170)把部分请求发给 HWND，其余请求只发给线程。[下拉菜单](../../../source/combo_box/src/win32/combo_box_popup.cpp#L98)使用 `TrackPopupMenuEx`。进入原生模态循环后，发给线程的消息可能丢失。[微软说明了该限制](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-postthreadmessagew#remarks)。此时等待结果的调用方缺少其他完成通知。

独立程序只链接已安装的 SDK。每个请求都在新进程中单独测试，由一个工作线程发起，使用 `GetGUIThreadInfo` 核实菜单状态。

| 工作线程请求 | 两种配置的实测结果 |
| --- | --- |
| 菜单关闭时调用 `set_title()` | 成功返回 |
| 菜单打开时调用 `size()` | 菜单仍然打开时已返回 |
| 菜单打开时分别调用 `set_title()`、`close()`、`destruct()` | 菜单取消 2.5 秒后仍在等待，窗口仍响应 `WM_NULL` |

**复验要求。** 消息调度要覆盖原生模态循环和窗口销毁过程。每个已接受请求都应恰好完成一次，返回执行结果或明确的拒绝原因。覆盖菜单、移动与拉伸、关闭竞争和回调重入，保留回调期间拒绝不安全析构的约束。当前队列持有调用方栈上请求的地址，仅让等待超时返回会留下失效指针。

### S2 · 关闭通知早于子控件清理完成

**冻结生命周期接口前需要明确。** 原生关窗时，[父窗口](../../../source/main_windows/src/win32_d2d1/main_windows_close.cpp#L25)在 `WM_DESTROY` 中唤醒 [`wait_closed()`](../../../source/main_windows/src/main_windows_commands.cpp#L211)。测试把子控件的 `on_destroy()` 暂停在同步点。两种配置下，回调还没结束，`wait_closed()` 已返回 `SUCCESS`。测试全程保留了两个对象，验证了执行顺序，没有触发对象提前释放。

[窗口文档](../../../source/main_windows/docs/zh/README.md#wait_closed)正文描述的是关闭通知，索引则写着等待原生窗口销毁。当前请把它当作通知使用。等调用方和回调结束、`destruct()` 成功后再释放控件。后续要统一承诺，明确哪些调用可以与 `destruct()` 并发，并加入阻塞子控件回调的测试。本轮 `sdk.close_order` 特意按“回调结束后才能返回”这一更强的条件验收。

### S3 · 公开声明和文档

[模型](../../../source/model/include/view_ferry/model.hpp)及部分[观察模块](../../../source/observation/include/view_ferry/observation.hpp)头文件在命名空间内直接定义类型，未遵循两级声明约定。[Control 文档](../../../source/control/docs/zh/README.md)遗漏 `parent()` 和 `child_count()`。[Dialog 文档](../../../source/dialog/docs/zh/README.md)缺少接口索引、示例和结果尚不可用时的 `INVALID_STATE` 说明。[`state()`](../../../source/main_windows/src/main_windows_state.cpp#L6)把派发失败统一映射为 `FAILED`，会丢失错误码。应说明区别或增加可返回错误码的查询接口。

本轮改动通过 `git diff --check`。对整个分支检查时，`docs/plans/control_library.md`、`examples/two_windows_demo.cpp` 和窗口测试中的 `nested_close.cpp`、`two_windows.cpp` 仍存在多余的文件尾空行，均早于本轮审查。

## 需求符合度

| 项目 | 证据及剩余工作 |
| --- | --- |
| 上下文菜单 | [已确认范围](../../plans/zh/control_library.md#首个完整里程碑)包含 `ContextMenu`。当前 [Menu](../../../source/menu/include/view_ferry/menu.hpp) 是内嵌控件，ComboBox 的弹出菜单属于私有实现。对外声称覆盖完整范围前，需要提供独立接口或明确延期。 |
| 自定义模型 | [`ValueModel` 和 `ItemModel`](../../../source/model/include/view_ferry/model.hpp#L57)要求实现 `subscribe()`。外部 C++11 派生类无法构造未公开定义的订阅状态，也无法调用私有 `install()`。目前可委托内置模型转发。应提供受支持的通知机制，验证自定义模型的订阅及取消。 |
| 自定义绘制 | [设计文档](../../zh/design.md)描述了可选的平台绘制上下文。[Windows 实现](../../../source/control/src/win32_d2d1/control_paint.cpp#L218)中默认绘制直达 D2D，公开的 `Control::on_draw` 则绘制到 CPU 表面再上传位图。派生 Button 重写该方法后收到了 0 次回调，普通 Control 在 Release 收到 4 次、Debug 收到 5 次。需写清当前可用路径，原生自绘扩展仍待实现。 |
| 嵌套滚动 | 展示厅调到 844 × 600，TextEdit 持有焦点。带预览区坐标的滚轮消息发给焦点窗口时，外页滚动 48 个单位，预览区不动。消息直达预览子控件时，内层滚动 48 个单位。[当前处理](../../../source/control/src/win32_d2d1/control_messages.cpp#L127)沿接收窗口的父链传播。还需分别验证[焦点路由](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-mousewheel)和指针路由下的实际滚动体验。 |
| 回归覆盖 | [展示厅冒烟测试](../../../examples/control_gallery_demo.cpp#L461)检查布局及程序化操作，[管理器冒烟测试](../../../examples/download_manager/smoke.cpp)检查队列语义和窗口重建。两者均未覆盖 S1。应补入真实菜单和关窗顺序测试。 |

### Windows 控件能力矩阵

展示厅包含下表前六行的 18 种内置控件。最后两行是应用级能力。表中列出已有测试的代表项目，值与生命周期测试无法证明实际画面正确。

| 类型 | 当前能力 | 测试或缺口 |
| --- | --- | --- |
| Button、TextEdit | 激活、UTF-8 输入与编辑 | [按钮交互](../../../source/button/test/interaction.cpp)、[编辑器](../../../source/text_edit/test/lifecycle.cpp) |
| Label、Image、Separator、ProgressBar | 文本、BGRA 图像、分隔线、进度 | 度量、值和生命周期，缺少逐控件视觉基线 |
| CheckBox、ToggleSwitch、RadioButton | 复选、开关、互斥选择 | 前两项有值和生命周期测试，[单选按钮](../../../source/radio_button/test/lifecycle.cpp)另有输入测试 |
| ComboBox、Slider | 可编辑下拉框、拖动 | [弹出菜单](../../../source/combo_box/test/interaction.cpp)、[拖动](../../../source/slider/test/interaction.cpp)，S1 待修 |
| Panel、ScrollView、TabView、Toolbar | 响应式布局、嵌套与导航 | 布局、生命周期和部分像素检查，滚轮效果受接收窗口影响 |
| ListView、Menu、StatusBar | 模型选择、纵向菜单及状态反馈 | 列表滚动、菜单输入和状态值 |
| Dialog | 应用提供内容，库负责生命周期和结果 | [生命周期](../../../source/dialog/test/lifecycle.cpp)，原生模态行为由应用负责 |
| ContextMenu | 安装包缺少公共接口 | 没有独立交互测试 |

## 打包与长期运行

- **静态 SDK。** 移动安装目录后，无版本号的 `find_package(ViewFerry CONFIG REQUIRED)` 与示例重建均通过。MSVC 宿主采用[源码子目录接入](../../zh/CONTRIBUTING.md#以子目录接入源码)时，`BUILD_SHARED_LIBS=OFF` 正常，开启后控件 DLL 链接报 `LNK1181`，找不到 `view_ferry_drawing.lib`。建议明确静态目标，或在配置阶段提示 Windows 动态库暂不支持。
- **版本识别。** 带版本条件的查找报告 `version: unknown`。[安装规则](../../../CMakeLists.txt#L45)尚未提供包版本文件。待版本策略明确后补充版本与兼容性检查。
- **历史记录。** 一个隐藏窗口挂载单个 ProgressBar，不接入订阅者，循环写入 0 至 100 共 40,000 次，最终修订号为 40,010。Release 进程私有内存从约 1.4 MiB 增至 10.2 MiB，析构后回落。[历史保留约定](../../../source/observation/docs/zh/README.md)要求在窗口生命周期内保存每个修订，能解释运行期间的增长。应保持有序投递，先做更长时间的测量再决定保留策略。

## 验证记录

Windows 11 26300，x64，Core i9-14900HX，MSVC 19.51，CMake 4.4.2，Ninja。分别全新构建 Debug 和 Release，独立安装后把各自目录改名为 `ViewFerry SDK`。命令见[快速入门](../../zh/quick_start.md#windows)和[安装包验证](../../zh/CONTRIBUTING.md#验证安装包)。运行全套测试时配置 `BUILD_TESTING=ON`。

| 检查 | 结果 |
| --- | --- |
| 每个配置的安装内容 | 39 个头文件逐一匹配，27 个库、28 个导出目标、10 个可执行文件，包含许可证、NOTICE 和中英文快速入门 |
| 每个配置的 MSVC 外部接入和示例 | C++14/17 两个程序、5 个安装版冒烟测试和 5 个重建示例测试全部通过 |
| 迁移后的 GCC 16.2 安装包 | 先包含 Windows 头，组合 C++11/17、Unicode、`NOMINMAX`，312/312 通过。28 个目标均可链接，两个关闭异常的调用方通过 |
| `712e6f8` 的 [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51516506944) | 两种配置各 99/99，此后到 `827cb13` 只改过 Markdown |
| 本地隔离桌面 CTest | Release 91/99，Debug 首轮 90/99、复跑 91/99。7 项像素检查失败，生命周期测试超过 10 秒。Debug 首轮额外出现的 ComboBox 超时在两种配置各复跑 5 次时均未出现 |
| 独立审查用例 | 每种配置 7/12。4 项失败复现 S1，1 项检查 S2 的更强条件。这些用例独立于仓库注册的 99 项测试 |

生命周期程序单独运行通过，Debug 耗时 42.7 秒，Release 耗时 48.6 秒。隔离桌面上的定向消息覆盖后台任务连点 16 次、滑块拖动、主题和工具栏切换、宽度 320 至 940 的缩放、示例任务、打开表单、紧凑模式及重开窗口。检查依据为窗口几何、响应和进程退出状态。真实帧率、物理鼠标捕获、跨屏 DPI 和完整画面仍待实机验收。全程没有切换用户桌面。

审查机器上的本地复现包为 `build/rc-review-827cb13/ViewFerry-Windows-review-827cb13.zip`，包含独立 CMake 工程、隔离桌面启动程序和各用例日志。解压后重建 Release，复现相同的 5 项失败。生成物未纳入 Git。

**审查时的下一工作单元** — 修复 S1，增加有明确时间上限的回归测试，用安装版下载管理器复验后再评估发布。
