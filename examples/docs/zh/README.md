# 示例

[English](../README.md) · **简体中文**

## Windows 和 Linux 任务站

使用包含远程示例的 SDK [启动主机、查看端、控制端和 Agent](remote_station.md)。
主机按共享策略过滤状态。查看端在本地绘制新采样点，遇到未知类型时显示占位符。

## 在 Windows 和 Linux 读取输入框

运行 `view_ferry_text_edit_button_demo`（Windows 上加 `.exe`），输入“你好世界”后点击 **Read field**。
[派生按钮](../../text_edit_button_demo.cpp)通过有类型的引用读取编辑框并更新结果标签。
内容不变时连续点击两次，控制台也会输出两行。

## Windows 和 Linux 共用的任务计数器

[Task Tally](../../button_demo.cpp) 只调用 C++11 公共接口。点击 **Mark task complete**，
拉宽窗口，在按钮新增的区域再点一次。标签显示完成任务的数量。按钮获得焦点后可以按空格或回车，
关闭窗口后程序退出。加上 `--smoke` 可在隐藏窗口中验证布局、授权点击、观察和关闭。

```powershell
cmake --preset release
cmake --build --preset release --target view_ferry_button_demo
.\build\release\view_ferry_button_demo.exe
```

Linux 用户请按 [X11 后端说明](../../../source/main_windows/docs/zh/linux_x11.md)构建。下面两组本机命名管道示例需要 Windows，展示厅、下载管理器和读取输入框示例也能在 X11 上运行。

## 主机、控制端与 Agent

```powershell
cmake --preset release
cmake --build --preset release --target view_ferry_interaction_demo
.\build\release\view_ferry_interaction_demo.exe
```

一个程序启动三个独立进程，分别显示[主机](../../interaction/host.cpp)、[控制端](../../interaction/client.cpp)和[只读查看端](../../interaction/observer.cpp)。审批计数只保存在内存中，不连接外部服务。

1. 在主机点击 **Record approval**，计数变成 1，来源为 **Local**。控制端和查看端显示相同的计数。
2. 在控制端点击 **Record approval**，主机核对点击时界面显示的修订号，计数变成 2，来源为 **Controller**。如果主机已发生变化，请先核对刷新后的状态。
3. 在主机点击 **Run Agent**。脚本子进程按角色和名称查找按钮，调用后读取新的状态。计数变成 3，来源为 **Agent**。主机每执行一次回调就输出一行。
4. 查看端按钮一直禁用，内部备注和 Agent 启动按钮只在主机显示。关闭主机结束会话。单独关闭任一子窗口后，主机仍可操作。

实窗查看端接收有界的增量批次和空闲心跳，控制端轮询过滤后的快照以刷新小型状态区。加上 `--smoke` 可以隐藏运行。主机执行控制端操作后故意断开连接，控制端重连查询回执、重放原请求，再验证过期修订和未知回执。随后 Agent 记录第 2 次审批。只读身份通过交互端点检查过滤结果并尝试一次被拒绝的点击。最终计数必须仍为 2。详见[交互协议](../../../docs/protocol/zh/observation_interaction.md)。

## 双进程只读窗口

```powershell
cmake --preset release
cmake --build --preset release --target view_ferry_read_only_demo
.\build\release\view_ferry_read_only_demo.exe
```

[主机](../../read_only/host.cpp)启动同目录下的[查看程序](../../read_only/viewer.cpp)。在主机上点击 **Pause transfer** 暂停，点击 **Resume transfer** 恢复，勾选 **Repeat when complete** 让任务循环。拖动主机窗口边缘，查看端客户区尺寸也会改变。查看端用原生控件重建窗口，禁用输入，对 `transfer_rate` 显示占位标签。**Private workspace** 只出现在主机。关闭任一窗口结束示例。

积压较多时，主机按有界批次发送变化，每次只通告本批末尾的修订号。查看端确认后，主机继续向本轮固定的终点发送。
重连时若游标与上次确认匹配，就从该游标继续。出现隐藏修订或客户区尺寸变化时，可以切换为最新的过滤快照。

添加 `--smoke` 可以隐藏运行、检查恢复过程并输出[管道测量值](../../../docs/measurements/zh/r7_read_only.md)。
冒烟测试还会积压 2,079 条变化，首批确认后断开管道，验证重连后以 `1,024 + 1,024 + 31` 条变化追到固定终点。
之后检查过滤快照能推进到最新修订，同时隐藏后续的私有控件更新和属性变化。
[只读协议](../../../docs/protocol/zh/observation_read_only.md)使用 Windows 本机管道，无需外部服务。

## 下载器示例

`download_demo.cpp` 会生成 `view_ferry_download_demo`。它展示一个包含开始
按钮、状态控件和自定义进度条的桌面下载窗口。传输过程使用模拟任务，后台线程
更新进度，原生窗口仍由 UI 线程管理。

在仓库根目录配置并构建 Debug 预设。

```powershell
cmake --preset debug
cmake --build --preset debug --target view_ferry_download_demo
build\debug\view_ferry_download_demo.exe
```

这个示例展示了应用层边界。任务可以运行在工作线程中，控件更新通过线程安全的
公共控件接口提交。

## 模拟下载管理器

运行[下载管理器](settings_download_demo.md)，点击 **Try 3 samples** 体验并发下载、暂停、重试和事件日志。任务执行途中关闭管理器，点击小窗的 **Open manager** 即可查看最新进度。

## 控件展示厅

![运行后台任务和原生图表的 X11 展示厅](../../../docs/media/gallery_x11.png)

在 Linux 的 X 桌面上运行 `./build/x11-release/view_ferry_control_gallery_demo`。用
`ctest --preset x11-release -R examples.gallery_x11` 在专用 Xvfb 上复验选镜像、
滑块向两端越界拖动、重复启动任务、进度更新时调整窗口尺寸和用上下文菜单切换为柱状图。

`control_gallery_demo.cpp` 会生成 `view_ferry_control_gallery_demo`。可以在 ComboBox 输入镜像名或按 F4 选择镜像。
方向键会跳过离线镜像。在文件名中间连续输入时，[模型绑定](../../../source/binding/docs/zh/README.md)保留光标位置。编辑文件名或镜像时，标题下方会更新预览。**Allow custom mirrors** 在自由输入和列表选择之间切换。
选择 Percent 或 Fraction，启动模拟任务并拖动滑块调整速度。关闭 **Limit speed** 后全速运行，**Reset speed** 恢复 64% 的限速。滑块获得焦点后按 Home 或 End 可跳到最小值或最大值。[后台任务](../../gallery_task.hpp)运行期间重复启动无效，完成后可以重新启动。工作线程读取[表单回调](../../gallery_inputs.hpp)更新的原子值。切换标签页或点击工具栏按钮也会移动预览区的滚动位置。

### 在任务运行期间编辑列表

1. 选中一行，按 F2 或点击 **Rename**，在 **Item name** 中输入名称。按 Enter 或点击 **Save** 保存，按 Esc 或点击 **Cancel** 放弃草稿。**Add** 按键选中新行，**Remove** 删除后清空选择。菜单通过[项目绑定](../../../source/binding/docs/zh/README.md)接收命令的启用状态。
2. 在编辑过程中点击 **Run background task**。工作线程会在列表顶部插入一条不可选的临时记录，任务结束后移除。行号可能变化，输入框保留草稿。
3. 尝试保存时，[编辑器](../../gallery_list.hpp)检查开始编辑时的[选择快照](../../../source/list_view/docs/zh/README.md)。如果列表有变化，选中项的键和原文仍一致，核对草稿后再次保存即可。如果原项已被其他写入者改名或删除，可以点击 **Save copy** 另存为新项，也可以取消。连续按 Enter 不会创建副本或覆盖他人的修改。

[交互测试](../../test/gallery_list.cpp)还覆盖并发改名、删除以及编辑过程中关窗。
默认客户区为 844 × 672。拖动窗口右边缘，双列控件组、容器和列表编辑区会改为单列。通过 **Dark theme** 和 **Light theme** 切换主题。可在预览区域内滚动或拖动滑块，到达边界后滚轮继续滚动外层页面。运行 `ctest --preset debug -R examples.responsive_gallery` 可在隐藏窗口中验证宽窄两种排列。

向下滚动到 **Sample throughput**，右击[图表](../../gallery_chart.hpp)，或聚焦后按 Shift+F10。选择 **Bar chart** 或 **Line chart** 切换柱状图和折线图，用 **Show grid** 控制网格，按 Esc 取消。图表使用固定样本，在 Windows 上演示 [D2D1Control](../../../source/control/docs/zh/d2d1_control.md)，在 X11 上演示 [CairoControl](../../../source/control/docs/zh/cairo_control.md)，两者共用原生 [ContextMenu](../../../source/menu/docs/zh/context_menu.md)。

```powershell
cmake --build --preset debug --target view_ferry_control_gallery_demo
build\debug\view_ferry_control_gallery_demo.exe
```
