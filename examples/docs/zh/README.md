# 示例

[English](../README.md) · **简体中文**

示例是使用 ViewFerry 公共接口的 Windows 小程序。

## 双进程只读窗口

```powershell
cmake --preset release
cmake --build --preset release --target view_ferry_read_only_demo
.\build\release\view_ferry_read_only_demo.exe
```

[主机](../../read_only/host.cpp)启动同目录下的[查看程序](../../read_only/viewer.cpp)。在主机上点击 **Pause transfer** 暂停，点击 **Resume transfer** 恢复，勾选 **Repeat when complete** 让任务循环。拖动主机窗口边缘，查看端客户区尺寸也会改变。查看端用原生控件重建窗口，禁用输入，对 `transfer_rate` 显示占位标签。**Private workspace** 只出现在主机。关闭任一窗口结束示例。

添加 `--smoke` 可以隐藏运行、检查恢复过程并输出[管道测量值](../../../docs/measurements/zh/r7_read_only.md)。[只读协议](../../../docs/protocol/zh/observation_read_only.md)使用 Windows 本机管道，无需外部服务。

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

`control_gallery_demo.cpp` 会生成 `view_ferry_control_gallery_demo`。可以在 ComboBox 输入镜像名或按 F4 选择镜像。
选择 Percent 或 Fraction，拖动滑块并点击 **Read slider value** 查看读数。
可以启动模拟后台任务、切换标签页，或用工具栏同时修改标签页和滚动位置。
通过列表旁的菜单添加、重命名和移除条目，观察模型修订号的变化。
默认客户区为 844 × 672。拖动窗口右边缘，双列控件组和三列容器会按各自断点改为单列。通过 **Dark theme** 和 **Light theme** 切换主题。可在预览区域内滚动或拖动滑块，到达边界后滚轮继续滚动外层页面。运行 `ctest --preset debug -R examples.responsive_gallery` 可在隐藏窗口中验证宽窄两种排列。

```powershell
cmake --build --preset debug --target view_ferry_control_gallery_demo
build\debug\view_ferry_control_gallery_demo.exe
```
