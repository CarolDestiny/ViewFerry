# Drawing API

[English](../README.md) · **简体中文**

`view_ferry::DrawingContext` 定义平台无关的绘制操作。不同后端可以使用不同的光栅算法或硬件加速，当前实现使用 CPU 整数光栅器。

| 头文件 | 命名空间 | CMake 目标 |
| --- | --- | --- |
| [`<view_ferry/drawing.hpp>`](../../include/view_ferry/drawing.hpp) | `view_ferry` | [`ViewFerry::drawing`](../../CMakeLists.txt) |

## 跨平台绘制一致性

相同的画布尺寸、缩放、初始内容、资源和命令序列应产生一致的外观。几何位置、尺寸、文字度量、裁剪和绘制顺序必须一致。纯色内部和未触及区域精确匹配。只有测试场景明确标出的边缘才允许有限的覆盖率差异，不允许用整图平均误差掩盖错位、裁剪泄漏或色偏。不同后端无需输出相同的缓冲区字节。

## CPU 参考实现

`DrawingSurface` 使用自上而下、紧密排列的预乘 BGRA8 缓冲区。每边最多 16,384 像素，总量最多 16,777,216 像素。分配失败返回 `OUT_OF_MEMORY`，保留原画布。输入颜色是非预乘的 8 位 sRGB 和 alpha；源覆盖混合对每个乘积分别取整，计算公式为 `(通道值 × alpha + 127) / 255`（整数除法）。

线段使用端点规范化的整数 Bresenham 算法，并包含两个端点。矩形和椭圆通过整数运算测试像素中心，并包含边界像素。圆角也使用相同的整数中心判定。描边定义为外部形状减去每边内缩描边宽度后的同类形状；矩形和椭圆使用相同规则。裁剪区域与画布边界求交。非法输入返回 `INVALID_ARGUMENT`，且不修改像素。

文字不会使用主机系统字体。调用方提供按 Unicode 码位顺序紧密排列的 8 位覆盖率掩码图集、固定字形单元尺寸和首个码位。不做文字塑形、字体回退、字距调整或隐式换行。所有平台必须传入完全相同的图集字节。每次调用期间，调用方必须保证被借用的字形图集有效。

## DrawingContext

`DrawingContext` 由 `DrawingSurface` 创建，或由 `Control::on_draw()` 接收。应用不能复制或自行构造上下文。控件的上下文仅在回调期间、所属 UI 线程上有效。绘制调用按顺序立即写入像素，不会分别排入窗口消息。

`bounds()` 返回整个画布的本地范围，不受裁剪影响。`Rect` 使用 `{x, y, width, height}`，`Color` 使用 `{r, g, b, a}`，每个通道范围为 0–255。

```cpp
Rect bounds() const noexcept;
ErrorCode fill_rect(Rect rect, Color color) noexcept;
ErrorCode draw_rect(Rect rect, Color color, int width = 1) noexcept;
ErrorCode fill_rounded_rect(Rect rect, int radius, Color color) noexcept;
ErrorCode draw_rounded_rect(Rect rect, int radius, Color color,
                            int width = 1) noexcept;
ErrorCode fill_ellipse(Rect rect, Color color) noexcept;
ErrorCode draw_ellipse(Rect rect, Color color, int width = 1) noexcept;
ErrorCode draw_line(Point start, Point end, Color color) noexcept;
ErrorCode set_clip(Rect rect) noexcept;
ErrorCode measure_text(const std::u32string& text, const BitmapFont& font,
                       Size& result) const noexcept;
ErrorCode draw_text(Point origin, const std::u32string& text,
                    const BitmapFont& font, Color color) noexcept;
```

所有几何和半径均使用整数像素。矩形宽高必须为正。描边宽度必须为正，且不超过较短边的一半。圆角半径必须在零到较短边一半之间；圆角描边还要求半径不大于描边宽度。`set_clip()` 替换当前裁剪区，不提供裁剪栈。空交集有效，但不会绘制像素。

`DrawingSurface::reset()` 使用指定颜色清空画布，并将裁剪区恢复为完整边界。尺寸相同的重置会复用已分配内存。`pixels()` 返回借用指针；尺寸变化重置或画布析构后指针失效。

## 控件自绘示例

继承 [Control](../../../control/docs/zh/README.md)，在所属 UI 线程的回调中使用 `event.context`。`event.origin` 和 `event.size` 描述脏矩形，不是整个控件的边界。挂载后调用 `invalidate()` 请求重绘；回调内再次请求重绘不会取消当前帧。

```cpp
#include <view_ferry/control.hpp>

class Badge final : public view_ferry::Control {
protected:
    void on_draw(const view_ferry::ControlDrawEvent& event) noexcept override {
        auto& ctx = event.context;
        const auto box = ctx.bounds();
        const int radius = box.width >= 16 && box.height >= 16 ? 8 : 0;
        const auto result =
            ctx.fill_rounded_rect(box, radius, {36, 100, 220, 255});
        if (result != view_ferry::ErrorCode::SUCCESS) {
            on_draw_error(result);
        }
    }
};
```

## 视觉验收

场景契约、CTest 标签以及参考字节和原生呈现的分工见[视觉验收页](visual_acceptance.md)。

## 验证

[视觉测试](../../test/visual.cpp) 检查圆角、裁剪、叠放和位图文字。半径为 2 的红色圆角画在透明底上，指定的外侧像素允许 alpha 为 0–96，内侧为 223–255；字形掩码为 128 的位置允许 127–129。预乘红色通道必须等于 alpha，蓝绿通道保持为零。这些范围只适用于对应场景，不是全局容差。

[参考像素测试](../../test/pixels.cpp) 只对 CPU 参考实现做逐字节回归检查。[测试矩阵](../../../../.github/workflows/drawing.yml) 在 Linux、Windows 和 macOS 的 Debug、Release 配置中分别运行两组测试。Windows 另行检查原生呈现。新增后端应运行相同的视觉场景，不必复制 CPU 的舍入算法。
