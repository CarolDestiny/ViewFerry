# RadioButton

`ViewFerry::RadioButton` 是可选中的文本控件。激活操作会把选中状态设为 `true`。
组内互斥由应用代码或后续的组控制器负责，控件不会修改其他实例的状态。它通过同步
且线程安全的请求提供 UTF-8 标签文本和选中状态。Win32 后端使用 Direct2D 和
DirectWrite 绘制单选标记以及标签。

观察类型是 `radio_button`。挂载后的控件发布 `text` 和 `checked` 属性。
