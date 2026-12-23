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

`control_gallery_demo.cpp` 会生成 `view_ferry_control_gallery_demo`。它把实时交互区和
控件目录区分开，避免把所有控件堆在一个窄区域里。实时交互区包含文本编辑、点击循环选择
的 ComboBox、复选框、单选框、开关、可持续拖动的 Slider 和后台任务。控件目录区展示
Panel、滚动视图、标签页、工具栏、图像、菜单和模型驱动的 ListView。后台任务还会从工作
线程更新 `ProgressBar` 和 `StatusBar`，可以在窗口移动时检查跨线程控件更新是否保持流动。

```powershell
cmake --build --preset debug --target view_ferry_control_gallery_demo
build\debug\view_ferry_control_gallery_demo.exe
```
