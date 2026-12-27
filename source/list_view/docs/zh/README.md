# ListView

[English](../README.md) · **简体中文**

`view_ferry::ListView` 展示 [ItemModel](../../../model/docs/zh/README.md)。
通过 `set_model(&model)` 绑定借用的模型。调用方需要让模型保持存活，直到
`set_model(nullptr)` 返回或列表销毁。列表脱离窗口和重新挂载时会保留绑定。销毁
列表前需要先从窗口分离。

## 更新与线程

- 可以在后台线程写入模型。变更通知会向窗口线程请求刷新，发送后立即返回。多个修订
  可以合并到同一次刷新，仍可通过 `ItemModel::changes_since()` 读取完整变更历史。
- `item_count()`、`current_index()`、`selected_item()`、`selection()` 和
  `model_revision()` 在返回快照前处理待刷新状态，`refresh()` 可强制重新读取模型。
  挂载时这些操作在窗口线程执行，分离时会串行执行。内置模型在同一把锁下复制条目
  和修订号。自定义模型使用默认快照并遇到持续写入时，操作可能返回
  `INVALID_STATE`。列表会保留上一份快照，下次刷新时可以重试。
- `model_revision()` 返回当前显示快照的修订号，未绑定时返回零。挂载的列表会发布
  `item_count`、`current_index` 和 `model_revision` 三个观察属性，隐藏时也会更新。

## 选择

`set_current_index()` 选择已启用的条目，传入 `NO_SELECTION` 清除选择。选择禁用
条目或传入越界索引会返回 `INVALID_ARGUMENT`。

`set_current_key(const std::string& key)` 在同一次请求中刷新模型、查找键并
选中对应条目。键必须非空，且恰好对应一个已启用的条目。空键、重复键、禁用
条目和不存在的键都会返回 `INVALID_ARGUMENT`，不会额外改变选择。查找前的
模型刷新仍会保留、移动或清除原有选择。

`selection(ListSelection& result) const noexcept` 从同一份已同步的模型快照
复制索引、完整条目和修订号。结果包含 `index`、`item` 和 `revision`，可直接
用于需要确认某个显示版本的操作。模型在返回前后都可能继续变化。没有选择时，
`selection()` 和 `selected_item()` 返回 `INVALID_STATE`。调用失败时，
`selection()` 保留输出原值。

使用稳定、唯一且非空的条目键，使选中状态随条目移动。选中条目被移除或禁用时清除
选择。对于空键，只要原索引仍有已启用的空键条目，就保留原索引。更换模型会清除选择。

点击已启用的行即可选择。上下方向键在已启用的行之间移动，Home 和 End 分别选择
首个和末个已启用的行。使用键盘导航时选中行会保持在可视范围内。

在 Windows 和 Linux X11 上，列表获得焦点且选中行后按 F2，窗口线程会调用
`on_edit_requested()`。
可以在这个回调中调用 `selection()`，打开自己的编辑器，保存时检查对应版本。
[展示厅](../../../../examples/gallery_list.hpp)让 F2 与菜单中的 Rename 共用编辑流程。
新增虚函数后，请将派生控件与库一起重新编译。

可以覆盖 `on_selection_changed(index)` 处理选择变化，包括选中条目移到其他
索引或清除选择（`NO_SELECTION`）。单独更新选中条目的文本时，索引保持不变。
挂载时回调在窗口线程执行。分离时回调由调用线程在列表解锁后执行，因此多个
线程同时操作分离的列表时，回调可能并行。同步刷新也可能触发回调。
`selection()` 会在回调运行前保存本次结果，因此回调中的重入操作不会改变
外层调用捕获的快照。

鼠标滚轮在 Windows 上按系统设置滚动，在 X11 上每格滚动三行。滚动和模型
更新期间保留当前选择。滚动到列表顶部或底部后，继续向同方向滚动会把滚轮输入
交给外层 `ScrollView`。右键或 Shift+F10 会调用继承的 `on_context_menu()`。

Windows 的 Direct2D 绘制和 X11 的 Cairo/Pango 绘制都根据主题字体和间距
计算行高，鼠标选中使用同一个行高。超出可用宽度的文字以省略号显示，
模型保留完整文本。

列表的首选高度为四行，首选宽度上限为 240 个客户区单位。布局可分配更多空间。窗口变窄时，列表按行高重新测量，不会把之前拉伸的高度当成新的最小高度。

## 验证

[选择测试](../../test/selection.cpp)覆盖按键选择、后台增删和模型切换、读失败
保留输出，以及挂载和分离时的回调重入。
[X11 交互测试](../../test/x11_interaction.cpp)覆盖原生绘制、行滚动、
鼠标和键盘选择、F2、上下文菜单请求和窗口关闭。
