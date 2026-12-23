# Label

`ViewFerry::Label` 是轻量级文本显示控件。公共接口保存经过校验的 UTF-8 文本，
并且独立于当前渲染后端。

```cpp
view_ferry::Label label;
label.set_text("Ready");
std::string text;
label.text(text);
```

Win32 后端通过控件的 Direct2D 绘制目标使用 DirectWrite 绘制文本。控件的
observation 类型是 `label`，提交后的文本以 `text` 属性发布。
