# Label

[English](../README.md) · **简体中文**

`view_ferry::Label` 是轻量级文本显示控件。公共接口保存经过校验的 UTF-8 文本，
并且独立于当前渲染后端。

```cpp
view_ferry::Label label;
label.set_text("Ready");
label.set_style(view_ferry::LabelStyle::HEADING);
std::string text;
label.text(text);
```

Win32 后端通过控件的 Direct2D 绘制目标使用 DirectWrite 绘制文本。控件的
观察类型是 `label`，提交后的文本以 `text` 属性发布。挂载时采用非默认
样式的标签会发布 `style`，取值为 `title`、`heading` 或 `muted`。
挂载时采用默认正文样式的标签省略该属性。挂载后切回 `BODY` 会发布 `body`。
重复设置当前样式不会增加观察修订号。

`LabelStyle::BODY` 使用主题的正文字号和文字颜色。`TITLE` 使用 1.5 倍字号，
`HEADING` 使用 1.2 倍字号。`MUTED` 保留正文字号，并使用主题的弱化文字颜色。
`set_style` 拒绝无效的枚举值，`style` 读取当前样式。两者都可以在挂载前后调用。
挂载后，调用会等窗口 UI 线程处理完毕再返回。发布失败时，`set_style` 返回错误
并保留原有样式。

`measure(available_width, size)` 按当前字体、主题的水平内边距和可用宽度测量
文本换行后的尺寸。挂载后，文本或样式更新成功会请求重新布局。
