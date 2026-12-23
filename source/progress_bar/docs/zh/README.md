# ProgressBar 接口

**简体中文** · [English](../README.md)

`view_ferry::ProgressBar` 是显示有界数值的 `Control` 子窗口。默认范围是
0 到 100。写入范围外的值会被限制到最近的端点。

| 头文件 | 命名空间 | CMake 目标 |
| --- | --- | --- |
| [`<view_ferry/progress_bar.hpp>`](../../include/view_ferry/progress_bar.hpp) | `view_ferry` | `ViewFerry::progress_bar` |

## 接口

```cpp
ErrorCode set_range(unsigned int minimum, unsigned int maximum) noexcept;
ErrorCode range(unsigned int& minimum, unsigned int& maximum) const noexcept;
ErrorCode set_value(unsigned int value) noexcept;
ErrorCode value(unsigned int& result) const noexcept;
```

`set_range()` 拒绝 `minimum >= maximum` 的范围，并保留原范围。有效范围被接受
后，当前值会被限制到新范围内。`set_value()` 也会限制输入值。所有操作都可以
在挂载前调用，也可以由应用程序工作线程调用。挂载后，请求会按照 `Control` 的
常规队列同步在所属 UI 线程执行。

控件通过 observation host 发布 `minimum`、`maximum` 和 `value` 属性。范围更新会
发布范围以及更新后的值。

## 绘制

Win32 后端使用 Direct2D 绘制浅色圆角轨道和蓝色圆角填充。公共头文件不包含
Win32 或 Direct2D 类型。控件脱离窗口时以及不支持某个后端时，范围和值接口仍然
可以使用。

## 验证

`test/value.cpp` 覆盖默认范围、范围更新、值限制、非法范围和脱离窗口状态。
Windows 下的 `test/lifecycle.cpp` 覆盖挂载、UI 线程请求和正常脱离。
