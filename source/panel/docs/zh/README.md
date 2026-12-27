# Panel

[English](../README.md) · **简体中文**

## 概览

`view_ferry::Panel` 管理一组子控件，可以使用约束、行、列或网格布局。公共类型位于 [panel.hpp](../../include/view_ferry/panel.hpp)，CMake 目标是 `ViewFerry::panel`。

## API 索引

| API | 用途 |
| --- | --- |
| [set_flow_layout](#布局选项) | 选择布局模式、内边距、间距和窄窗口断点 |
| [add_child 和 remove_child](#子控件登记) | 登记和解除借用的子控件 |
| [set_child_layout 和 clear_child_layout](#子控件布局) | 更新或解除子控件布局规则 |
| [child_count 和 relayout](#查询和重排) | 读取登记数量或重新布局 |

## 使用说明

Panel 借用子控件。登记的控件必须存活到移除登记，或者所属 Panel 脱离且登记被清除。销毁控件对象前，先脱离原生控件或关闭所属窗口。同一个待挂载子控件只能登记到一个 Panel，嵌套的 Panel 不能形成环。使用 Panel 管理已登记子控件的挂载、位置和大小。

操作遵循 Control 的线程路由。挂载前，应用线程可以记录配置并通过 `measure` 测量。挂载后，请求在所属窗口线程执行。重排期间重入修改同一个 Panel 会返回 `INVALID_STATE`。窗口关闭时也可能返回关闭错误。Panel 默认不接收键盘焦点。

启用 Linux X11 后端时，嵌套 Panel 沿用相同的尺寸规则，Tab 可以访问符合条件的
后代控件。Cairo 先填充普通 Panel 的主题背景，再绘制其中的子控件。

在 Windows 上，直接使用 `Panel` 时，后端通过 Win32 绘制 DC 用主题背景色
填充脏区，子窗口仍由各自的绘制器处理。派生类可以通过
[`Control::on_draw()`](../../../control/docs/zh/README.md#回调)自定义外观。
普通 Panel 仍保存 `set_error()` 设置的校验状态，背景没有默认错误边框。

## API 参考

### 布局选项

```cpp
ErrorCode set_flow_layout(const PanelFlowLayout& layout) noexcept;
```

`PanelFlowLayout::mode` 默认为 `CONSTRAINTS`。`padding` 是整个 Panel 的内边距。`gap` 是相邻单元格之间的布局间距，可以设置为非负整数，默认 `-1` 表示读取主题间距。`columns` 是网格的正整数列数上限，默认为两列。`collapse_below` 默认为零。设置正断点时，Panel 宽度低于断点就把行或网格改为单列布局。

- **约束**根据扣除内边距的 Panel 为每个子控件定位，使用[锚点和尺寸解析器](../../../layout/docs/zh/README.md)，并按需测量内容尺寸。
- **行**按插入顺序沿水平方向分配宽度。自动宽度使用内容首选尺寸。拉伸宽度按权重分配剩余空间，有轨道达到最大值时，剩余的空间继续分给其他可拉伸轨道。
- **列**按测量高度竖向堆叠子控件，自动宽度可以填满扣除内边距后的宽度。拉伸高度按权重分配超出内容首选高度的部分。
- **网格**按插入顺序填充各行，列宽之差至多为一个单位。行高取决于这一行里最高的控件，对齐规则决定较窄或较矮的控件在单元格中的位置。

流式模式应用外边距、尺寸、最小与最大尺寸和对齐方式。锚点用于约束模式。横向空间不足时，单元格可以小于控件要求的最小宽度。行和网格可以用断点应对窄窗口。列或网格可以在垂直方向超出 Panel，在有溢出的页面中可以使用按内容测量的 [ScrollView](../../../scroll_view/docs/zh/README.md)。隐藏的子控件保留布局空间。空单元格会被放到父控件的可见范围外，子控件本身的显示设置保持原样。

模式、内边距、间距、列数上限或断点无效时返回 `INVALID_ARGUMENT`。调用成功会保存配置，已挂载的 Panel 会在返回前更新其子控件。

### 子控件登记

```cpp
ErrorCode add_child(Control& child,
                    const LayoutConstraints& constraints = LayoutConstraints()) noexcept;
ErrorCode remove_child(Control& child) noexcept;
```

`add_child` 使用有效的约束登记一个未挂载、未登记的子控件。已挂载的 Panel 立即挂载并布局该控件，未挂载的 Panel 会在进入窗口树时挂载已登记的控件。无效约束或循环返回 `INVALID_ARGUMENT`，重复登记、控件已经挂载、未找到登记时返回 `INVALID_STATE`，分配失败返回 `OUT_OF_MEMORY`。

`remove_child` 让已登记的子控件脱离，并重排其他控件。如果脱离成功，后续重排失败时子控件仍处于脱离状态。清除布局规则会保留登记。

### 子控件布局

```cpp
ErrorCode set_child_layout(Control& child,
                           const LayoutConstraints& constraints) noexcept;
ErrorCode clear_child_layout(Control& child) noexcept;
```

`set_child_layout` 更新有效规则，按需恢复控件的自动布局。`clear_child_layout` 将控件移出自动布局，并保留它当前的位置和大小，便于调用方自行管理。两个函数都要求控件已登记。

### 查询和重排

```cpp
ErrorCode child_count(std::size_t& result) const noexcept;
ErrorCode relayout() noexcept;
```

`child_count` 包含待挂载与手动定位的控件，仅在成功时更新输出。`relayout` 按当前配置布局已挂载的子控件，Panel 尚未挂载时直接成功。原生尺寸变化以及已调度的内容或主题更新也会触发重排。继承的 `measure(available_width, result)` 在给定正宽度时报告首选尺寸，使用与实际布局相同的行宽分配和网格列宽。失败时保留输出。

## 示例

```cpp
#include <view_ferry/label.hpp>
#include <view_ferry/panel.hpp>

int main() {
    view_ferry::Label title;
    view_ferry::Label details;
    view_ferry::Panel card;
    view_ferry::PanelFlowLayout layout;
    layout.mode = view_ferry::PanelLayoutMode::GRID;
    layout.columns = 2;
    layout.collapse_below = 480;
    layout.padding = {12, 12, 12, 12};

    using view_ferry::ErrorCode;
    if (card.set_flow_layout(layout) != ErrorCode::SUCCESS ||
        card.add_child(title) != ErrorCode::SUCCESS ||
        card.add_child(details) != ErrorCode::SUCCESS) {
        return 1;
    }
    view_ferry::ControlSize measured;
    return card.measure(320, measured) == ErrorCode::SUCCESS ? 0 : 1;
}
```

在宽度为 320 时，Panel 按单列测量两个标签，实际挂载后也使用相同的断点。参见[响应式布局测试](../../test/responsive.cpp)。
