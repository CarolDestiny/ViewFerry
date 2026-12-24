# 布局 API

[English](../README.md) · **简体中文**

## 概览

`ViewFerry::layout` 通过 `view_ferry` 命名空间的 [layout.hpp](../../include/view_ferry/layout.hpp) 提供几何规则。解析器独立于 Win32、控件和渲染。[Panel](../../../panel/docs/zh/README.md) 的约束布局和流式布局使用这些规则。

## API 索引

| API | 用途 |
| --- | --- |
| [LayoutValue](#取值) | 表示锚点或尺寸规则 |
| [LayoutConstraints](#约束) | 保存两个轴的规则、外边距、大小限制和对齐方式 |
| [layout_validate](#验证与解析) | 验证一组独立的规则 |
| [layout_resolve](#验证与解析) | 根据父矩形求出子矩形 |

## 使用说明

父矩形、边距、尺寸限制和结果使用相同的整数单位。分数值按最接近的整数舍入，恰好位于中间时向远离零的方向取整。输入与输出由调用方拥有，多个线程可以同时解析不同的矩形。

## API 参考

### 取值

| 函数 | 规则 |
| --- | --- |
| `LayoutValue layout_auto() noexcept` | 锚点未指定。约束布局的自动尺寸填满可用区间。 |
| `LayoutValue layout_pixels(float value) noexcept` | 指定位置或尺寸。位置可以为负。 |
| `LayoutValue layout_percent(float value) noexcept` | 取对应父级尺寸的 0 到 100 百分比。 |
| `LayoutValue layout_stretch() noexcept` | 在解析器中填满可用区间，在流式容器中权重为 1。 |
| `LayoutValue layout_stretch(float weight) noexcept` | 在流式容器中分配剩余空间。使用有限的正权重。为兼容旧值，权重为零时按 1 处理。 |
| `LayoutValue layout_content() noexcept` | 使用传给解析器的内容宽度或高度。 |

### 约束

`LayoutConstraints` 的锚点与尺寸默认为自动，`LayoutInsets` 外边距默认为零，最小尺寸为零，最大尺寸为 `INT_MAX`。`min_width`、`min_height`、`max_width` 和 `max_height` 在解析尺寸规则后限制结果。最小尺寸可以超出父级范围。容器可以再应用自己的裁切规则。

外边距加到对应的锚点偏移上。只有一侧指定锚点时，控件贴住该侧。同时指定两个锚点或两侧都未指定时，`horizontal_alignment` 和 `vertical_alignment` 可以取 `START`、`CENTER`、`END` 或 `STRETCH`。解析器将 `STRETCH` 对齐到可用区间起点，尺寸由尺寸规则决定。固定尺寸控件指定两侧锚点且使用默认对齐时，按左侧或上侧锚点定位。

`LayoutRect` 包含原点和尺寸，`LayoutSize` 只保存测量尺寸。

### 验证与解析

```cpp
ErrorCode layout_validate(const LayoutConstraints& constraints) noexcept;
ErrorCode layout_resolve(const LayoutRect& parent,
                         const LayoutConstraints& constraints,
                         LayoutRect& result) noexcept;
ErrorCode layout_resolve(const LayoutRect& parent,
                         const LayoutConstraints& constraints,
                         const LayoutSize& content,
                         LayoutRect& result) noexcept;
```

取值类型无效、数值超出范围、数值非有限、外边距或最小尺寸为负、最大尺寸小于最小尺寸时，验证返回 `INVALID_ARGUMENT`。解析还会拒绝负的父级或内容尺寸以及无法表示的坐标。失败时保留 `result`。

三参数重载使用零作为内容尺寸，在填充区间长度为负时返回 `INVALID_ARGUMENT`。带内容尺寸的重载接受非负的 `content`，填充区间长度为负时从零开始应用最小与最大尺寸。容器在刚挂载或缩放过程中可能暂时很小，可以使用这个重载。

## 示例

```cpp
#include <view_ferry/layout.hpp>

int main() {
    view_ferry::LayoutConstraints rules;
    rules.right = view_ferry::layout_pixels(12);
    rules.width = view_ferry::layout_content();
    rules.max_width = 120;
    rules.margin.right = 4;

    view_ferry::LayoutRect result;
    const auto code = view_ferry::layout_resolve(
        {0, 0, 300, 48}, rules, {160, 22}, result);
    return code == view_ferry::ErrorCode::SUCCESS &&
                   result.x == 164 && result.width == 120 ? 0 : 1;
}
```

示例将内容宽度为 160 个单位的控件右对齐，宽度限制为 120 个单位，右侧留出 16 个单位。参见[布局测试](../../test/resolve.cpp)。
