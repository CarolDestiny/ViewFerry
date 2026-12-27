# D2D1Control API

[English](../d2d1_control.md) · **简体中文**

继承 `view_ferry::D2D1Control` 后，可以直接在 Direct2D 目标上绘制 Windows
自定义控件。它继承 [Control](README.md) 的挂载、输入、焦点和重绘接口。

| 头文件 | 命名空间 | CMake 目标 |
| --- | --- | --- |
| [`<view_ferry/d2d1_control.hpp>`](../../include/view_ferry/d2d1_control.hpp) | `view_ferry` | [`ViewFerry::control`](../../CMakeLists.txt) |

| 接口 | 用途 |
| --- | --- |
| [`D2D1Control`](#d2d1control) | Windows 原生自绘控件的基类 |
| [`on_draw_d2d1()`](#on_draw_d2d1) | 在所属 UI 线程绘制自定义内容 |
| [`D2D1DrawEvent`](#d2d1drawevent) | 读取客户区尺寸、资源代次和借用的绘制目标 |

## 调用约定

- 此类型仅在面向 Windows 编译时可用。使用绘制目标的方法时，需包含 Windows SDK
  的 `<d2d1.h>`。
- 应用拥有派生对象，必须在其成员析构前完成卸载。缓存的 Direct2D 资源应在
  所属 UI 线程的 `on_destroy()` 回调中释放。
- 事件和绘制目标仅在本次绘制回调内借用。所有绘制都在同一 UI 线程执行。
  `BeginDraw`、`EndDraw` 和画面呈现由 ViewFerry 负责。回调压入的裁剪区域和图层
  必须成对弹出，并保留框架的外层裁剪区域。
- ViewFerry 在调用绘制方法前用控件主题的背景色清理受损区域。通过
  `set_error(true)` 开启校验状态时，自定义内容绘制成功后会叠加主题错误边框。

首次使用 Direct2D 绘制时，顶级窗口在自己的 UI 线程上创建单线程工厂。
后代控件共用这个工厂，各自保有 HWND 绘制目标和缓存的绘制资源。调整尺寸、
DPI 变化或绘制目标恢复后，后续绘制继续使用这个工厂。原生窗口关闭时，
工厂在后代释放绘制目标后由所属 UI 线程释放。控件重新挂载到另一个窗口时，
使用该窗口的工厂及新的绘制目标代次。

## 接口详情

### D2D1Control

此类提供受保护的构造函数和公有虚析构函数。对象构造时选择 Direct2D 绘制路径。
跨平台自绘控件继续使用 [`Control::on_draw()`](README.md#回调)，内置控件继续由
各自的平台绘制器负责。

### on_draw_d2d1

```cpp
virtual ErrorCode on_draw_d2d1(const D2D1DrawEvent& event) noexcept = 0;
```

使用客户区坐标绘制。ViewFerry 将绘制裁剪到受损范围，并在绘制目标重建或调整
尺寸后重绘整个客户区。进入回调时，一个绘制单位对应一个客户区像素。每次回调
都从框架设置的变换、抗锯齿、文字渲染参数、标记与 DPI 开始，框架在回调结束后恢复这些属性。

发出绘制命令后返回 `SUCCESS`。回调返回的错误会传递给 `on_draw_error()`。
框架检测到 Direct2D 状态、资源或呈现错误时，会报告 `WINDOW_OPERATION_FAILED`。
Direct2D 要求重建目标时，ViewFerry 会安排下一次重绘。在回调中调用
`invalidate()` 会在本次绘制完成后安排重绘。和 Control 一样，排队请求在等待时
可能在当前回调内分发其他消息。

### D2D1DrawEvent

| 字段 | 含义 |
| --- | --- |
| `ControlSize size` | 整个客户区的像素尺寸 |
| `Theme theme` | 当前帧的主题快照。回调重入时更改主题，新值在之后的绘制中生效。 |
| `std::uint64_t target_generation` | 值变化后丢弃缓存中依赖绘制目标的资源。尺寸调整、重建和重新挂载可改变此值。 |
| `ID2D1RenderTarget& target` | 借用的 Direct2D 绘制目标 |

## 使用示例

```cpp
#include <view_ferry/d2d1_control.hpp>

#include <d2d1.h>
#include <wrl/client.h>

class Canvas final : public view_ferry::D2D1Control {
protected:
    view_ferry::ErrorCode on_draw_d2d1(
        const view_ferry::D2D1DrawEvent& event) noexcept override {
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        if (FAILED(event.target.CreateSolidColorBrush(
                D2D1::ColorF(event.theme.accent), brush.GetAddressOf()))) {
            return view_ferry::ErrorCode::WINDOW_OPERATION_FAILED;
        }
        event.target.FillRectangle(
            D2D1::RectF(4, 4, static_cast<float>(event.size.width - 4),
                        static_cast<float>(event.size.height - 4)),
            brush.Get());
        return view_ferry::ErrorCode::SUCCESS;
    }
};
```

将画布尺寸设为大于 8 × 8，然后挂载到 [MainWindows](../../../main_windows/docs/zh/README.md)。
[Direct2D 控件测试](../../test/d2d1_control.cpp)覆盖绘制分发、资源代次、绘制错误和延迟 DPI 重置。
