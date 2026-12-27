# ContextMenu

[English](../context_menu.md) · **简体中文**

`view_ferry::ContextMenu` 在 Windows 或 Linux X11 上从控件内指定的位置弹出菜单。应用决定
何时打开菜单，并处理选中的命令。包含
[view_ferry/context_menu.hpp](../../include/view_ferry/context_menu.hpp)，
链接 `ViewFerry::menu`。

## 接口索引

| 接口 | 行为 |
| --- | --- |
| `ContextMenu::show(anchor, position, items, selected_id)` | 弹出菜单，等待用户选择命令或关闭菜单。 |

## 调用约定

在定位控件所属的 UI 线程调用。控件需已挂载，且控件、祖先控件和所属窗口
均须可见、启用。在这两个后端上重写 `Control::on_context_menu()` 可响应
右键、菜单键和 Shift+F10。控件处理请求后返回 `true`。鼠标请求的位置
使用定位控件的客户区像素坐标。键盘请求的 `keyboard` 为 `true`，
`position` 为 `{0, 0}`。可在相关内容附近另选一个局部坐标。定位控件和输出
字符串须存活到 `show()` 返回。

菜单使用传入的条目快照。每项须有唯一且非空的 UTF-8 ID。
ID 和 UTF-8 命令标签都不能包含 NUL 字节。标签里的 `&` 按原样显示。将 `enabled` 设为
false 可禁用命令，`checked` 用于显示勾选。对于 `MenuItemKind::SEPARATOR`，
两个标记均须为 false。此接口支持单层命令和分隔线。

原生菜单在同一 UI 线程运行模态消息循环。调用回调会等待菜单结束，期间还能
处理其他排队的窗口和控件请求。处理结果时要考虑可能发生过的重入。布局
期间、其他线程、正在打开原生菜单或移动和缩放窗口时，均不可弹出菜单。
工作线程发出的请求会经过控件的同步派发路径，在所属 UI 线程拒绝执行。

## 返回值与关闭

- 返回 `SUCCESS` 时，`selected_id` 是所选的已启用命令 ID。结果为空表示
  菜单没有返回命令，例如用户按下 Escape，或者定位控件及其某个祖先被
  隐藏或禁用。开始跟踪菜单后，Win32 也会把跟踪错误报告为未返回命令。
- 列表为空、ID 重复、文本无效或条目类型不受支持时，返回
  `INVALID_ARGUMENT`。
- 定位控件未挂载、禁用或隐藏，调用线程不符，原生模态循环已开启，或后端
  无原生上下文菜单时，返回 `INVALID_STATE`。
- 内存分配失败返回 `OUT_OF_MEMORY`。原生菜单创建、准备或定位失败返回
  `WINDOW_OPERATION_FAILED`。
- 请求派发前因关窗中断时，可能返回 `WINDOW_CLOSING`。所有错误均保留
  `selected_id` 原值。
- 菜单打开时，`MainWindows::close()` 会取消菜单。此时控件回调仍在运行，
  所以返回 `INVALID_STATE`。回调结束后可再次关闭。见
  [窗口生命周期](../../../main_windows/docs/zh/README.md)。

## 示例

```cpp
#include <utility>
#include <view_ferry/context_menu.hpp>

class Message : public view_ferry::Control {
public:
    explicit Message(std::vector<view_ferry::MenuItem> items) noexcept
        : items_(std::move(items)) {}

protected:
    bool on_context_menu(
        const view_ferry::ContextMenuEvent& event) noexcept override {
        const auto position = event.keyboard ? view_ferry::ControlPosition{8, 8}
                                             : event.position;
        std::string selected;
        if (view_ferry::ContextMenu::show(*this, position, items_, selected) ==
                view_ferry::ErrorCode::SUCCESS &&
            selected == "details") {
            // Open the details view.
        }
        return true;
    }

private:
    std::vector<view_ferry::MenuItem> items_;
};
```

挂载控件之前先准备条目列表。例如把一项的 ID 设为 `details`、标签设为
`Show details`，再将包含该项的列表传给 `Message` 构造函数。

内嵌的 [Menu](README.md) 控件是窗口布局的一部分，通过自己的回调处理命令。
ContextMenu 会直接返回命令 ID。
