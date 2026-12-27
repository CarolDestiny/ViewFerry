# CairoControl

[English](../cairo_control.md) · **简体中文**

在 Linux X11 上自定义绘制时可以继承 [`CairoControl`](../../include/view_ferry/cairo_control.hpp)。
[控件展示厅的图表](../../../../examples/gallery_chart.hpp)在 X11 上用 Cairo，在 Windows 上用
[Direct2D](d2d1_control.md) 绘制同一组数据。如果希望两个平台共用绘制代码，可以实现
[`Control::on_draw`](README.md)。

| CMake 目标 | 能力宏 | 头文件 |
| --- | --- | --- |
| `ViewFerry::control` | `VIEW_FERRY_HAS_CAIRO` | `<view_ferry/cairo_control.hpp>` |

链接该目标即可使用 Cairo 头文件和库。安装包根据构建选项提供能力宏，Windows 和无原生后端的构建省略该类型。

```cpp
#include <view_ferry/cairo_control.hpp>

class Marker final : public view_ferry::CairoControl {
    view_ferry::ErrorCode on_draw_cairo(
        const view_ferry::CairoDrawEvent& event) noexcept override {
        cairo_set_source_rgb(event.context, 0.1, 0.35, 0.8);
        cairo_rectangle(event.context, 0, 0, event.size.width, 3);
        cairo_fill(event.context);
        return view_ferry::ErrorCode::SUCCESS;
    }
};
```

## 绘制约定

- `on_draw_cairo` 在窗口的 UI 线程执行。只能在本次回调中使用借用的 `context`，由 ViewFerry 管理其寿命。
- `size` 表示整个控件的尺寸，`theme` 是当前帧的主题快照。ScrollView 滚动时，控件局部坐标保持不变。
  [Cairo 子表面](https://www.cairographics.org/manual/cairo-cairo-surface-t.html#cairo-surface-create-for-rectangle)
  受窗口和祖先的可见区域约束，直接绘制到当前帧，无须另建可移植像素缓冲。
- 回调返回错误码时，后端通知 `on_draw_error`，也会检查 Cairo 状态。下一个控件使用独立的绘制上下文。
  [回归测试](../../test/cairo_control.cpp)覆盖子控件裁剪、错误的状态恢复、兄弟控件重绘和重新挂载。
- 内置控件继续直接调用自己的平台绘制器。需要替换外观或输入行为时，可以定义自己的派生控件。
