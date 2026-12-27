# ToggleSwitch

[English](../README.md) · **简体中文**

`view_ferry::ToggleSwitch` 是紧凑的二态开关。它在挂载前后都可以读取和设置选中状态，
并发布 `checked` 观察属性。Windows 使用 Direct2D 绘制圆角轨道和滑块，
Linux X11 使用 Cairo 绘制。在控件外释放指针会取消点击。隐藏、禁用或失焦会
清除当前按压。[X11 交互测试](../../test/x11_interaction.cpp)覆盖这些输入路径
和轨道绘制。

重写受保护的 `on_toggled(bool checked) noexcept`，可接收鼠标点击或获得焦点后按空格、回车造成的切换。
回调在选中状态和对应观察记录更新后，由所属 UI 线程调用。回调内可以通过公开接口读写状态。
初始化和程序化写入不会调用它，包括来自模型或远程副本的更新。重复设置相同状态不会新增观察修订。
