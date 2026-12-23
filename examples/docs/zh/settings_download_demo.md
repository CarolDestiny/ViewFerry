# 设置与下载示例

`settings_download_demo.cpp` 使用 ViewFerry 公共控件构建一个小型桌面设置页。
示例使用 `Panel` 组织控件，用 `TextEdit` 编辑目标路径，用 `ComboBox` 选择镜像，
用 `Slider` 选择优先级，用 `CheckBox` 设置重试选项，并用 `ProgressBar` 展示模拟下载。

状态文本存储在 `MutableValueModel` 中。`ValueBinding` 把模型 revision 投递给 `Label`，
因此工作线程只修改应用状态，标签更新仍然通过公共控件接口进入所属 UI 队列。

任务是模拟任务，不访问网络或文件系统。

当这个示例纳入默认示例集合时，可以在根 CMake 中注册为
`view_ferry_settings_download_demo`。
