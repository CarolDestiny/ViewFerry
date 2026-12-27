# Slider API

[English](../README.md) · **简体中文**

`view_ferry::Slider` 是支持范围、步进和方向的整数控件。
包含 [`<view_ferry/slider.hpp>`](../../include/view_ferry/slider.hpp)，并链接
[`ViewFerry::slider`](../../CMakeLists.txt)。

## 属性

范围默认为 0 至 100，初始值为 0，步进为 1，方向为水平。
`set_range(minimum, maximum)` 要求 `minimum < maximum`，并把当前值限制
在新范围内。`set_value(value)` 会把请求值限制在当前范围内。
`set_step(step)` 要求步进为正数。`set_orientation(orientation)` 接受
`HORIZONTAL` 和 `VERTICAL`。非法参数返回 `INVALID_ARGUMENT`。

设置和查询遵循 [Control 调用约定](../../../control/docs/zh/README.md)。
未挂载时访问本地状态，挂载后由所属 UI 线程处理。设置成功返回时，逻辑状态
已经提交。

## 用户编辑

在 Windows 和 Linux X11 上，左键按下时会把指针位置映射到范围内。滑块随
拖动持续更新，并以释放位置结束拖动。移过轨道任一端时，值限制在最近端点。
失去捕获、失焦、隐藏或禁用会取消拖动。控件获得焦点后，每次方向键按下会按
设定步进调整。Home 跳到最小值，End 跳到最大值。Windows 忽略按键重复事件。

派生类可以重写以下受保护的回调。

```cpp
virtual void on_value_edited(int value) noexcept;
```

每次输入实际提交了不同的值，所属 UI 线程会调用一次。进入回调时，控件值和
对应的观察记录已写入。基类回调没有额外动作。公开设置接口、范围变化、模型
绑定更新、初始化以及结果相同的输入都不会触发回调。

处理左键释放时，会先结束本次拖动并释放鼠标捕获，再就最终位置调用回调。
在回调里调用同步接口可能继续分发消息，后续编辑可能在本次回调返回前执行。
控件需要保持存活，并遵循 [Control 的挂载与寿命约定](../../../control/docs/zh/README.md#挂载与寿命)。

## 观察

挂载时发布 `minimum`、`maximum`、`value`、`step` 和 `orientation`。
此后的写入只发布实际变化的字段。每次成功的值变化都有独立的观察修订。
更新范围时，先按需扩大边界，再写入限制后的值，最后收窄边界。每条修订中的
当前值都保持在已发布的范围内。如果发布失败，此前已提交的范围变更仍然有效。
重试设置接口可以继续应用剩余变更。

[Win32 交互测试](../../test/interaction.cpp)覆盖重复移动、释放捕获、键盘输入
和回调内模型写回。[X11 交互测试](../../test/x11_interaction.cpp)覆盖水平及
垂直拖动、越过端点、键盘操作、取消拖动和原生像素。
