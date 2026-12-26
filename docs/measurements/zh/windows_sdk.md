# Windows 开发版 SDK 复验

[English](../windows_sdk.md) · **简体中文**

`e8f4b4a` 补齐了[首轮审查](windows_release_review.md)发现的公开扩展接口缺口。`f0bd737` 更新了随包安装的快速入门。[CMake 包](../../zh/quick_start.md)使用开发版本号 `0.1.0`，支持 `0.1.0 EXACT`。当前不承诺跨构建的 ABI 兼容性。新增 `Control::on_context_menu` 虚接口后，库和使用方需要一起重编译。尚未创建发布标签。

## 试用扩展接口

1. 按[安装包验证](../../zh/CONTRIBUTING.md#验证安装包)运行独立接入程序。[应用自己的模型](../../../toolchain/installed_consumer/custom_model.cpp)通过 `ModelChangeSource` 接入 `ValueBinding` 和 `ListView`。[并发用例](../../../source/model/test/change_source.cpp)让写入者 1 暂停通知，等写入者 2 发起投递后再恢复。观察者依次收到修订 1、2，每条只收到一次。用例还覆盖回调内写入、自行取消、其他线程取消，以及四个线程共写入 4,000 条变更。
2. 运行 `view_ferry_control_gallery_demo.exe`，滚动到 **Sample throughput**。右击[图表](../../../examples/gallery_chart.hpp)，选择 **Bar chart**，按 Shift+F10 关闭 **Show grid**，再次打开菜单后按 Esc，检查选项保持不变。还可以切换主题、缩窄窗口。图表使用固定样本。
3. [D2D1Control](../../../source/control/docs/zh/d2d1_control.md) 在回调借用的目标上绘制，内置控件保持独立的直接绘制路径。Windows [菜单测试](../../../source/menu/test/context_menu_interaction.cpp)覆盖右键、菜单键、两种 F10 消息、原生指针和键盘请求、取消与关窗。[弹出菜单](../../../source/menu/docs/zh/context_menu.md)目前支持单层命令。

## 显示与首帧绘制

本机 Release 审查中，从紧凑模式重开下载管理器时，偶尔超过 2.5 秒响应上限。诊断使用 Windows 11 build 26300、MSVC 19.51 x64、Win32 隔离桌面和模拟任务。探针在重开的管理器可见后，同步发送第一条 `WM_NULL`，将单次等待上限设为 15 秒以记录慢请求。下表是每版各五次的往返耗时，单位为毫秒。

| 实现 | 样本 | 中位数 |
| --- | --- | ---: |
| `35be054`，同步更新子控件 | 2484、2484、2297、2375、2453 | 2453 |
| `e8f4b4a`，显示时只立即刷新背景 | 2016、1969、1985、1969、1984 | 1984 |

在同一场景中分别计时，重开时 `ShowWindow` 用时 2,000 至 2,016 毫秒。原来的 `UpdateWindow` 会递归刷新子控件，两次测得额外耗时 266 和 281 毫秒。[可见性命令](../../../source/main_windows/src/win32_d2d1/main_windows_visibility.cpp)现在立即刷新顶级窗口露出的背景，子控件交给消息循环绘制。原来 2.5 秒的限时检查连续通过五次。系统激活窗口仍可能延迟返回。这组数据只反映非活动桌面的消息响应，无法据此判断帧率或首帧上屏时间。

[首帧回归测试](../../../source/main_windows/test/show_first_frame.cpp)暂停子控件绘制，在释放回调前检查 `show()` 已成功返回。旧版在这一步失败，修复版连续通过 12 次。

## 验证结果

Debug 和 Release 均已完成下列检查。

| 环境 | 每种配置的结果 |
| --- | --- |
| [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51873928138) | 全量 111/111，安装包接入 4/4，重建示例 6/6 |
| [Linux CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51873928183) | X11 53/53，可移植配置 46/46，安装包接入 4/4，重建示例 1/1 |
| [绘制 CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51873928164) | Windows、Ubuntu 和 macOS 均通过 |
| 本机迁移安装目录 | GCC 16.2 C++11/17、MSVC 19.51 C++14/17 分别单独编译 41 个公共头文件，接入测试各通过 4/4。MSVC 另通过 6 项安装示例、6 项重建示例和 12 项独立审查用例。 |

展示厅独立探针预期的子窗口数从 58 更新为 61，增加了图表位于提示文字下方的检查。解压后的 Release SDK 通过展示厅多种菜单入口和管理器展开菜单关窗测试，115 个文件与安装目录逐一匹配。

本机 GCC 在[隔离桌面](../../../toolchain/isolated_ctest/zh/README.md)各通过 103/111。与[上次复验](windows_stabilization.md)相同的七项像素读回失败，36 个窗口的生命周期测试超过 10 秒。该程序单独运行通过，Debug 用时 40.46 秒，Release 用时 38.37 秒。另一次每组 18 个窗口的对照中，裸 Win32 和 SDK 显示窗口后的 USER/GDI 计数增长接近，仅靠这些计数无法判定库存在泄漏。

## `90feb1c` 表单试用包

七种控件新增用户操作回调，虚接口有变化，应用需要与库一起重编译。在[展示厅](../../../examples/gallery_inputs.hpp)修改文件名、选择镜像并在任务运行期间调整限速。预览应随输入更新。关闭限速后滑块禁用，工作线程在下一步读取新速度。

| 环境 | Debug 和 Release 各自的结果 |
| --- | --- |
| [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51879159241) | 125/125 项测试、4/4 项独立接入、6/6 项重建示例 |
| [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51879159265) | X11 59/59、无原生后端 50/50、独立接入 4/4、重建示例 1/1 |
| [绘制一致性](https://github.com/CarolDestiny/ViewFerry/actions/runs/51879159299) | Windows、Ubuntu 和 macOS 均通过 |
| 本机迁移安装目录 | GCC 和 MSVC 均验证了 41 个独立头文件和 4/4 项接入。MSVC 另从空目录构建并通过 6/6 项安装示例、6/6 项重建示例及 12/12 项独立审查。 |

`ViewFerry-win64-msvc-0.1.0-90feb1c-review.zip` 解压后 116 个文件与 Release 安装目录逐字节一致。解压版展示厅通过三种菜单入口测试，管理器在弹窗开启时正常退出，另通过五次重新打开测试。安装版又连续五次通过原有的 2.5 秒响应检查。

本机 GCC 在独立桌面各通过 117/125。此前七项像素读回仍失败，生命周期测试超过 10 秒，单独运行通过，Debug 耗时 54.64 秒，Release 耗时 36.44 秒。两次全量测试中组合框交互通过，另一次 Debug 复跑没有高亮弹出菜单第二行。

## `38020aa` 可编辑控件试用包

[控件能力表](../../zh/controls.md)列出 18 种可挂载到 Windows 窗口的内置控件。[独立接入程序](../../../toolchain/installed_consumer/custom_model.cpp)让一个模型同时驱动 ListView、ComboBox 和 Menu。[展示厅输入测试](../../../examples/test/gallery_inputs.cpp)在文件名中间连续插入两个字符，核对两条模型修订，并用方向键跳过离线镜像。[任务测试](../../../examples/test/gallery_task.cpp)连续启动 25 次，验证只启动一个任务，将速度调到最高，等两处进度都达到 100，再次启动并在新任务运行时关闭窗口。

| 环境 | Debug 和 Release 各自的结果 |
| --- | --- |
| [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51883470144) | 测试 134/134、独立接入 4/4、重建示例 6/6 |
| [Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51883470076) | X11 64/64、无原生后端 55/55、独立接入 4/4、重建示例 1/1 |
| [绘制一致性](https://github.com/CarolDestiny/ViewFerry/actions/runs/51883470098) | Windows、Ubuntu 和 macOS 均通过 |
| 本机 SDK | GCC 16.2 和 MSVC 19.51 分别使用两种语言标准独立编译 45 个头文件，通过 4/4 项接入。MSVC 另通过 6/6 项安装示例、6/6 项重建示例和 12/12 项独立审查。 |

两种 GCC 构建各连续三轮通过 21 项聚焦测试。独立桌面全量各通过 126/134。七项像素读回仍失败，36 个窗口的压力测试超过 10 秒。单独运行通过，Debug 耗时 48.60 秒，Release 耗时 40.45 秒。另在 WSL 无原生后端的 Debug 构建启用 AddressSanitizer 与 UndefinedBehaviorSanitizer，通过 55/55。

`ViewFerry-win64-msvc-0.1.0-38020aa-review.zip` 解压后 121 个文件与 Release 安装目录逐字节匹配。解压版通过了展示厅图表菜单交互和管理器展开弹窗时关窗的测试。另解压到包含中文和空格的 `试用 目录`，由 MSVC 重新构建，接入程序 4/4、随包示例 6/6 均通过。

### 模拟任务调速

Windows 11 构建 26300、MSVC x64 Release 环境下，每版在独立桌面分别启动三次安装版展示厅。外部探针向子窗口发送定向消息并跟踪工作线程。每次低速任务开始后再点击启动 24 次，始终只有同一工作线程。另一次任务先以最低速度运行 1.5 秒，再定向拖动滑块至最高。每个进程最后一次试验在传输过程中关闭窗口。

| 构建 | 低速完成（毫秒） | 高速重启完成（毫秒） | 拖动后剩余耗时（毫秒） | 关闭（毫秒） |
| --- | ---: | ---: | ---: | ---: |
| `66f1989` 每次更新后等待 | 10905 | 1559 | 1429 | 238 |
| `38020aa` 按稳定时钟安排更新 | 10025 | 1020 | 920 | 220 |

表中是每版三个进程的中位数。另一个探针直接编译随包示例源码并读取进度属性。新版三次高速采样为每秒 94.65 至 100.76 步。这里测量的是受系统调度影响的模拟任务进度，不能据此估算实屏帧率或网络速度。

## 在后台任务运行时编辑列表

`9d93b4b` 的[展示厅列表](../../../examples/gallery_list.hpp)支持重命名、冲突恢复与取消。TextEdit 和 ListView 增加虚接口，使用方及派生控件需要一起重新编译。[交互测试](../../../examples/test/gallery_list.cpp)向真实窗口发送定向消息，核对中文提交、撤销隔离和 14 个修订，覆盖工作线程插入、移位、改名和删除。编辑期间关闭窗口不会自动保存草稿。

- 两种配置的 [Windows](https://github.com/CarolDestiny/ViewFerry/actions/runs/51887162024) 各通过 142/142，[Linux](https://github.com/CarolDestiny/ViewFerry/actions/runs/51887161917) 各通过 X11 67/67、无原生后端 58/58。WSL 下开启 ASan 和 UBSan 后通过 58/58。
- 两种 MSVC 配置的迁移安装各通过 4 个独立接入测试、6 个安装示例检查、6 个重建示例检查和 12 项独立审查。逐个核对 45 个公共头文件，解压后校验全部 122 个文件。在含中文与空格的目录重新解压，4 个接入测试和 6 个重建示例再次通过。
- 三轮外部 Release 测试中，运行时追加 24 次启动操作仍只有原任务。全速重启耗时 1004.5 至 1009.5 毫秒，运行中关闭耗时 211.3 至 248.9 毫秒。按原生子窗口边界检查，客户区宽度 643 像素时列表与编辑器上下排列，644 像素时并排。全部在私有桌面进行，没有注入系统键鼠输入。
- 两种 GCC 配置各连续三次通过 36 项聚焦测试，私有桌面全量均通过 134/142。仍有七项像素检查失败，36 窗口压力测试超过 10 秒时限。单独运行时 Debug 用时 42.55 秒，Release 为 36.46 秒，均通过。
- [首次构建](https://github.com/CarolDestiny/ViewFerry/actions/runs/51886179661)中，MSVC Debug 在默认构造向量时为调试迭代器分配内存，故障注入让该构造直接终止。`28e09f2` 将监听器复制构造放进异常处理范围。[回归测试](../../../source/model/test/builtin_subscription.cpp)依次让每次分配失败，检查输出和历史保持原状，再验证删除仅提交一次。原有超时设置保持不变。

### 模型历史读回

两个内置模型都保留全部修订。`9d93b4b` 直接用游标定位连续历史中下一条变化，分配失败时保留上次输出。以下对比 `28e09f2` 与 `9d93b4b`。环境为 i9-14900HX、Windows 11、MSVC x64 Release，读取线程固定在逻辑处理器 8。项目模型反复改写同一行，值模型写入整数，各积累 20 万条修订。

| 模型 | 返回条数 | 优化前 | 优化后 |
| --- | ---: | ---: | ---: |
| 项目 | 0 | 181.66 微秒 | 24.22 纳秒 |
| 项目 | 1 | 178.51 微秒 | 30.08 纳秒 |
| 项目 | 32 | 178.23 微秒 | 39.84 纳秒 |
| 值 | 0 | 189.07 微秒 | 24.61 纳秒 |
| 值 | 1 | 188.75 微秒 | 29.30 纳秒 |
| 值 | 32 | 189.35 微秒 | 38.28 纳秒 |

每个范围先预留输出空间。每个进程测 11 批，每批 256 次，表中取三个进程各自中位数的中位数。批次结束后逐条核对内容和顺序。逻辑处理器 0 上的短区间读回也有改善，完整复制 6.4 MB 时不同核心间的耗时波动较大。此处没有计入首次分配、并发写入和绘制。

## 后台窗口与私有桌面诊断

预览窗或进度窗可以用 [`show_inactive()`](../../../source/main_windows/docs/zh/README.md#show_inactive) 显示而不请求激活。原有 `show()` 行为保持不变。[焦点测试](../../../source/main_windows/test/show_inactive.cpp)检查原生标记、原窗口的焦点以及新窗口后续能否接收输入。[首帧测试](../../../source/main_windows/test/show_first_frame.cpp)暂停子控件绘制，检查两种显示请求能否返回。[X11 测试](../../../source/main_windows/test/x11_inactive.cpp)在单独的 Xvfb 显示服务里模拟窗口管理器，检查映射前的初始焦点提示。真实桌面的窗口管理器自行决定是否采纳。

[36 窗口测试](../../../source/main_windows/test/repeated_lifecycle.cpp)每轮创建三个窗口，共 12 轮。下表为 `58931cd` 在 Windows 11 build 26300、GCC 16.2、非活动私有桌面上测得的总耗时，单位为秒。原测试保留 10 秒时限，另行启动相同的程序并计时至结束。新增的 `--inactive` 用例还逐个检查窗口可见状态。

| 配置 | 常规显示 | 不请求激活，连续三次 |
| --- | ---: | --- |
| Debug | 48.56 | 0.12、0.10、0.11 |
| Release | 38.50 | 0.07、0.08、0.07 |

不链接 ViewFerry 的独立 Win32 对照程序使用 `SW_SHOW` 时用时 46.54 秒，其中 `ShowWindow` 占 46.335 秒，`UpdateWindow` 占 2.2 毫秒。原生 `SW_SHOWNOACTIVATE` 对照组在一秒内完成。库中使用 `SetWindowPos` 和 `SWP_NOACTIVATE`。这些数据仅用于分析私有桌面的等待，不能推算日常桌面的显示延迟。

另一组独立对照在四个同级子窗口中绘制两个不透明色块。三轮测试中，GDI 和 Direct2D DC 位图各有 36/36 个样本读到正确颜色。两个保留内容的 Direct2D HWND 目标分别开启和关闭立即呈现，均有 36/36 个样本报告遮挡。创建和 `EndDraw` 成功，但 `GetPixel` 和 `BitBlt` 都读到黑色。处理消息和调用 `DwmFlush` 后结果相同。这个实验可以独立复现读回限制。七项像素测试各自的失败原因仍需在可见桌面上验证。

## 发布前剩余工作

实体鼠标捕获、跨屏 DPI 和帧间隔仍需在实际显示环境验证。[历史存储](observation_storage.md)随修订数增长。[分页读回](observation_pages.md)限制单批输出并保留完整历史。
