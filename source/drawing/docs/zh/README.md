# Drawing API

[English](../README.md) · **简体中文**

`view_ferry::DrawingContext` 提供平台无关的整数光栅器。所有后端使用同一份实现；平台代码只能呈现已生成的像素缓冲区。

| 头文件 | 命名空间 | CMake 目标 |
| --- | --- | --- |
| [`<view_ferry/drawing.hpp>`](../../include/view_ferry/drawing.hpp) | `view_ferry` | [`ViewFerry::drawing`](../../CMakeLists.txt) |

## 像素契约

对相同的初始画布和相同顺序的绘制调用，自上而下、紧密排列的预乘 BGRA8 像素缓冲区就是绘制结果。所有平台的每个字节都必须完全相同，包括 alpha 和未触及像素。该契约针对 `DrawingSurface` 的输出，不允许容差、平台专用光栅器、浮点几何、系统字体回退、色彩配置文件转换、缩放或抗锯齿。原生窗口呈现器必须原样保留缓冲区字节，不能再次经过其他光栅器。操作系统合成器和物理显示器位于后续环节，不属于该契约。

`DrawingSurface` 每边最多 16,384 像素，总量最多 16,777,216 像素。坐标使用整数像素。颜色使用带直通 alpha 的 sRGB 编码 8 位通道；源覆盖混合会将每次预乘运算四舍五入到最近整数，恰好一半时向上。保存的像素字节为预乘 BGRA8。

线段使用端点规范化的整数 Bresenham 算法，并包含两个端点。矩形和椭圆通过整数运算测试像素中心，并包含边界像素。圆角也使用相同的整数中心判定。描边定义为外部形状减去每边内缩描边宽度后的同类形状；矩形和椭圆使用相同规则。裁剪区域与画布边界求交。非法输入返回 `INVALID_ARGUMENT`，且不修改像素。

文字不会使用主机系统字体。调用方提供按 Unicode 码位顺序紧密排列的 8 位覆盖率掩码图集、固定字形单元尺寸和首个码位。不做文字塑形、字体回退、字距调整或隐式换行。所有平台必须传入完全相同的图集字节。每次调用期间，调用方必须保证被借用的字形图集有效。

## DrawingContext

`DrawingContext` 由 `DrawingSurface` 创建，或由 `Control::on_draw()` 接收。应用不能复制或自行构造上下文。控件的上下文仅在回调期间、所属 UI 线程上有效。绘制调用按顺序立即写入像素，不会分别排入窗口消息。

```cpp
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

所有几何和半径均使用整数像素。矩形宽高必须为正。描边宽度必须为正，且不超过宽高的一半。圆角半径必须在零到较短边一半之间。`set_clip()` 替换当前裁剪区，不提供裁剪栈。空交集有效，但不会绘制像素。

`DrawingSurface::reset()` 使用指定颜色清空画布，并将裁剪区恢复为完整边界。尺寸相同的重置会复用已分配内存。`pixels()` 返回借用指针；尺寸变化重置或画布析构后指针失效。

## 验证

[`test/pixels.cpp`](../../test/pixels.cpp) 将每个输出字节与仓库中的预期像素和精确通道值比较。[`drawing 工作流`](../../../../.github/workflows/drawing.yml) 在 Linux、Windows 和 macOS 的 Debug、Release 配置运行相同测试。这些测试验证共享光栅器；未来每个平台的呈现后端还必须提供回读测试，证明字节在传输过程中没有转换。
