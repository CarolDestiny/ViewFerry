# 示例

示例是使用 ViewFerry 公共接口的 Windows 小程序。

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

## 控件展示厅

`control_gallery_demo.cpp` 会生成 `view_ferry_control_gallery_demo`。它使用紧凑的纵向分区，
在较窄的窗口中也能保持完整展示。交互区包含文本编辑、通过弹出菜单选择项目的 ComboBox、
复选框、单选框、开关和可持续拖动的 Slider。任务区展示后台线程更新 `ProgressBar` 和
`StatusBar`。
组合与目录区展示 Panel、滚动视图、标签页、工具栏、图像、菜单和模型驱动的 ListView。

```powershell
cmake --build --preset debug --target view_ferry_control_gallery_demo
build\debug\view_ferry_control_gallery_demo.exe
```
