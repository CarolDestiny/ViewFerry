# ListView

[English](../README.md) · **简体中文**

`view_ferry::ListView` 展示 [ItemModel](../../../model/docs/zh/README.md)。
通过 `set_model(&model)` 绑定借用的模型。调用方需要让模型保持存活，直到
`set_model(nullptr)` 返回或列表销毁。列表脱离窗口和重新挂载时会保留绑定。销毁
列表前需要先从窗口分离。

## 更新与线程

- 可以在后台线程写入模型。变更通知会向窗口线程请求刷新，发送后立即返回。多个修订
  可以合并到同一次刷新，仍可通过 `ItemModel::changes_since()` 读取完整变更历史。
- `item_count()`、`current_index()`、`selected_item()` 和 `model_revision()`
  在返回快照前处理待刷新状态，`refresh()` 可强制重新读取模型。挂载时这些操作在
  窗口线程执行，分离时会串行执行。内置模型在同一把锁下复制条目和修订号。自定义模型使用默认快照并遇到持续写入时，操作可能返回
  `INVALID_STATE`。列表会保留上一份快照，下次刷新时可以重试。
- `model_revision()` 返回当前显示快照的修订号，未绑定时返回零。挂载的列表会发布
  `item_count`、`current_index` 和 `model_revision` 三个观察属性，隐藏时也会更新。

## 选择

`set_current_index()` 选择已启用的条目，传入 `NO_SELECTION` 清除选择。选择禁用
条目或传入越界索引会返回 `INVALID_ARGUMENT`。当前未选中条目时，
`selected_item()` 返回 `INVALID_STATE`。

使用稳定、唯一且非空的条目键，使选中状态随条目移动。选中条目被移除或禁用时清除
选择。对于空键，只要原索引仍有已启用的空键条目，就保留原索引。更换模型会清除选择。

点击已启用的行即可选择。上下方向键在已启用的行之间移动，Home 和 End 分别选择
首个和末个已启用的行。使用键盘导航时选中行会保持在可视范围内。

Win32 绘制根据主题字体和间距计算行高，鼠标选中也使用同一个行高。
超出可用宽度的文字以省略号显示，模型保留完整文本。
