# Separator

`ViewFerry::Separator` 绘制一像素的视觉分隔线。默认方向是水平，可以在挂载前或
挂载后修改。

```cpp
view_ferry::Separator separator;
separator.set_orientation(
    view_ferry::SeparatorOrientation::VERTICAL);
```

Win32 后端使用 Direct2D 绘制分隔线。控件的 observation 类型是 `separator`，
当前方向通过 `orientation` 属性发布为 `horizontal` 或 `vertical`。
