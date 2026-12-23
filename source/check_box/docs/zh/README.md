# CheckBox

`ViewFerry::CheckBox` 是二态复选控件。它通过同步且线程安全的请求提供 UTF-8
标签文本和选中状态。Win32 后端使用 Direct2D 和 DirectWrite 绘制方框、勾选标记
以及标签。

观察类型是 `check_box`。挂载后的控件发布 `text` 和 `checked` 属性。
