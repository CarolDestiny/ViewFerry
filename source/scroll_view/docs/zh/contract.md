# ScrollView 合同说明

## 内容寿命

视图保存借用的 `Control&`。一个内容控件同一时间只能属于一个父控件。
已有内容仍然登记时，`set_content()` 应该拒绝第二个内容。`clear_content()` 在所属窗口
线程完成，完成后才释放借用登记。视图析构前要求内容已经清空，或者已经由窗口生命周期
解除挂载。

## 几何

`viewport_size()` 返回视图当前客户区尺寸。内容尺寸允许零，但不能为负数。每个轴的有效
范围为

```text
maximum_offset = max(content_extent - viewport_extent, 0)
```

`set_scroll_offset()` 保存限制后的结果，并把内容移动到 `(-offset_x, -offset_y)`。
使用相同限制结果重复请求时，不发布重复状态变化。

## 线程和旧请求

所有公共函数都可以从任意应用线程调用。控件挂载后的操作复用现有同步所属线程队列。
每次内容登记都有 generation。`clear_content()`、清空后的重新挂载和窗口关闭都会推进
generation，因此旧登记的排队几何操作返回 `INVALID_STATE`，不能修改新内容。

## 焦点和 observation

普通滚动不让 ScrollView 抢占焦点。只要后代窗口仍然挂载，滚动过程中保持其焦点。
已经解除或销毁的子控件不能再接收焦点或几何请求。状态使用 `content_width`、
`content_height`、`offset_x`、`offset_y` 和 `has_content` 这些逻辑属性发布。

## 必要测试

- 脱离窗口时的内容尺寸和偏移限制
- 视口小于或大于内容时的滚动范围
- 只有清空后才能替换内容
- 内容位置等于限制偏移的相反数
- 清空后拒绝旧几何请求
- 父窗口关闭时清空内容登记
- 滚动后保持后代焦点
- 公共头文件在 C++11 和 C++17 下编译
