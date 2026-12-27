# CheckBox

[English](../README.md) · **简体中文**

`view_ferry::CheckBox` 是二态复选控件。它通过同步且线程安全的请求提供 UTF-8
标签文本和选中状态。Win32 后端使用 Direct2D 和 DirectWrite 绘制方框、勾选标记
以及标签。

观察类型是 `check_box`。挂载后的控件发布 `text` 和 `checked` 属性。

重写受保护的 `on_toggled(bool checked) noexcept`，可接收鼠标点击或获得焦点后按空格、回车造成的切换。
回调在选中状态和对应观察记录更新后，由所属 UI 线程调用。回调内可以通过公开接口读写状态。
初始化和程序化写入不会调用它，包括来自模型或远程副本的更新。重复设置相同状态不会新增观察修订。

获得焦点时按 Esc 会先取消当前按压，再在所属 UI 线程调用 `void on_cancel() noexcept`。松开先前按下的键或鼠标不会再激活控件。Shift、Ctrl、标记为重复的按键事件以及 Windows 上的 Alt 或徽标键组合均跳过此回调。失焦、禁用等自动清理只会取消按压。
