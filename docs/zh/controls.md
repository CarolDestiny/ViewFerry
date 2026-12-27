# 控件能力表

[English](../controls.md) · **简体中文**

Windows 和 [Linux X11](../../source/main_windows/docs/zh/linux_x11.md) 均可挂载下表 18 种内置控件。最后一列列出可以绑定的数据或直接调用的方法。界面由应用组合，可以继承控件处理输入。后台任务可以在应用线程更新模型，窗口线程处理输入。

| 控件 | 原生后端 | 用途与回调 | 数据入口 |
| --- | --- | --- | --- |
| [Button](../../source/button/docs/zh/README.md) | Windows, X11 | `on_click` 给出点击来源，Esc 触发 `on_cancel` | 按钮文字 |
| [Label](../../source/label/docs/zh/README.md) | Windows, X11 | 标题、小标题、正文和弱化文字 | 文本 |
| [CheckBox](../../source/check_box/docs/zh/README.md) | Windows, X11 | 布尔状态、`on_toggled` 和 `on_cancel` | 勾选状态 |
| [ProgressBar](../../source/progress_bar/docs/zh/README.md) | Windows, X11 | 有范围的进度 | 整数值 |
| [TextEdit](../../source/text_edit/docs/zh/README.md) | Windows, X11 | 单行 UTF-8、Windows 输入法、撤销、`on_text_edited`、`on_submit` 和 `on_cancel` | `select_all`、`reset_text`，同值回送保留光标 |
| [ComboBox](../../source/combo_box/docs/zh/README.md) | Windows, X11 | 可编辑文字、下拉菜单、`on_selection_edited`、`on_text_edited`、`on_submit` 和 `on_cancel` | 带键选项及启用状态 |
| [RadioButton](../../source/radio_button/docs/zh/README.md) | Windows, X11 | 组内互斥和 `on_selected` | 选中状态 |
| [ToggleSwitch](../../source/toggle_switch/docs/zh/README.md) | Windows, X11 | 开关和 `on_toggled` | 开关状态 |
| [Slider](../../source/slider/docs/zh/README.md) | Windows, X11 | 拖动、方向键、Home、End 和 `on_value_edited` | 整数值 |
| [ListView](../../source/list_view/docs/zh/README.md) | Windows, X11 | 按键保持选择，`on_selection_changed` 通知变化，F2 触发 `on_edit_requested` | `set_model`、`set_current_key`，`selection` 返回带版本的快照 |
| [Menu](../../source/menu/docs/zh/README.md) | Windows, X11 | 命令 ID、分隔线和 `on_action` | 单层命令列表 |
| [Image](../../source/image/docs/zh/README.md) | Windows, X11 | 预乘 BGRA8 像素缓冲区 | `set_pixels` |
| [Separator](../../source/separator/docs/zh/README.md) | Windows, X11 | 水平或垂直分隔线 | `set_orientation` |
| [Panel](../../source/panel/docs/zh/README.md) | Windows, X11 | 借用子控件，支持约束和流式布局 | `add_child` |
| [ScrollView](../../source/scroll_view/docs/zh/README.md) | Windows, X11 | 单个内容控件、滚动偏移和垂直滚动条 | `set_content` |
| [TabView](../../source/tab_view/docs/zh/README.md) | Windows, X11 | 页面和 `on_selection_edited` | `add_page`、`set_current_index` |
| [Toolbar](../../source/toolbar/docs/zh/README.md) | Windows, X11 | 借用控件，每项可单独设置布局约束 | `add_item` |
| [StatusBar](../../source/status_bar/docs/zh/README.md) | Windows, X11 | 文字和可选进度 | 文本和 `set_progress` |

## 接入方式

- [模型与绑定](../../source/binding/docs/zh/README.md)可以把同一个项目模型接到 ListView、Menu 和 ComboBox。使用唯一、非空且不含 NUL 的 UTF-8 键。将同一份 `ListSelection` 的行号和版本传给 [`update_if_revision` 或 `remove_if_revision`](../../source/model/docs/zh/README.md)，避免重排后改错或删错行。窗口回调中可调用 `request_unbind()` 停止接受更新，之后在应用线程调用 `unbind()`，等它返回再释放借用的对象。
- 程序设置值不会触发表单的本地编辑回调。`ListView::on_selection_changed` 也会在应用修改选择或刷新模型导致选择变化时执行。[展示厅](../../examples/docs/zh/README.md#控件展示厅)用它更新菜单的启用状态。
- [查看器](../../source/observation_view/docs/zh/README.md)在两个后端均可重建 13 种内置控件。ListView、Menu、Image、TabView 和 ScrollView 需要额外的本地绘制器，否则显示占位符。默认禁用输入。交互模式下只对明确列出的按钮请求点击，[主机](../protocol/zh/observation_interaction.md)逐次核对授权。注册的绘制器可以显示[自绘控件共享的数据](../../source/control/docs/zh/shared_control.md)，其余类型显示为占位符。

## 窗口、弹出菜单和自绘

[MainWindows](../../source/main_windows/docs/zh/README.md) 为每个顶级窗口启动独立线程。两个平台的 [ContextMenu](../../source/menu/docs/zh/context_menu.md) 在定位控件旁弹出单层命令菜单。[Dialog](../../source/dialog/docs/zh/README.md) 管理打开、关闭和结果，由应用提供内容并管理模态输入与焦点。

继承 [Control](../../source/control/docs/zh/README.md) 并实现 `on_draw` 可以使用可移植绘图接口。Windows 专用控件可继承 [D2D1Control](../../source/control/docs/zh/d2d1_control.md)，直接绘制到借用的 Direct2D 目标。X11 自绘可继承 [CairoControl](../../source/control/docs/zh/cairo_control.md)。内置控件始终使用各自的原生默认绘制器。
