# 值和项目绑定

**简体中文** · [English](../README.md)

[绑定接口](../../include/view_ferry/binding.hpp) · [控件适配器](../../include/view_ferry/control_binding.hpp) · `ViewFerry::binding`

`ValueBinding` 将 `ValueModel` 的值单向传递给借用的 `ValueBindingTarget`。包含适配器头文件并链接对应的控件模块即可使用。提交设置表单时由应用主动读取输入字段。

| 适配器 | 模型类型 | 控件方法 |
|---|---|---|
| `TextBindingTarget<T>` | `TEXT` | `set_text` |
| `CheckedBindingTarget<T>` | `BOOLEAN` | `set_checked` |
| `IntegerBindingTarget<T>` | `INTEGER` | 接收整数的 `set_value` |

类型不匹配或整数转换溢出时返回 `INVALID_ARGUMENT`。控件自行检查取值范围和可编辑状态。

## 示例

```cpp
#include <view_ferry/control_binding.hpp>
#include <view_ferry/progress_bar.hpp>
#include <view_ferry/value_model.hpp>

view_ferry::ErrorCode example() noexcept {
    using namespace view_ferry;
    ModelValue amount;
    amount.kind = ModelValueKind::INTEGER;
    amount.integer_value = 25;
    MutableValueModel model(amount);
    ProgressBar bar;
    IntegerBindingTarget<ProgressBar> target(bar);
    ValueBinding link;
    return link.bind(model, target);
}
```

## 通过项目模型更新菜单

链接 `ViewFerry::binding` 和 `ViewFerry::menu`。绑定期间借用的对象需要保持存活。最后声明绑定，确保析构时先解绑。

```cpp
#include <view_ferry/menu_binding.hpp>

using namespace view_ferry;
MutableItemModel commands;
Menu menu;
MenuBindingTarget target(menu);
ItemBinding link;
// During setup, insert the initial commands or bind an empty model.
auto status = link.bind(commands, target);
```

[ItemBinding](../../include/view_ferry/item_binding.hpp) 将有序快照与对应版本传给 `ItemBindingTarget::apply_items`。向量只在调用期间有效，需要长期保存时请复制。[MenuBindingTarget](../../include/view_ferry/menu_binding.hpp) 把每行变成一条未勾选的命令，用 `key` 作为动作 ID，复制 `text` 和 `enabled`。键须唯一且非空，使用不含内嵌 NUL 字节的 UTF-8 字符串。替换列表会取消进行中的点击或按键。分隔线、勾选项和子菜单仍可用 `Menu::set_items` 直接指定。

命令列表不合法时保留上一次有效的菜单。初始化失败会取消订阅。建立绑定后更新失败仍可接收后续快照，下一次合法更新可恢复。模型写入返回值只表示数据提交结果，`last_error()` 可查询投递错误。[安装包接入示例](../../../../toolchain/installed_consumer/custom_model.cpp)将应用模型同时连接到 ListView 和 Menu。

## 更新与生命周期

- `bind(model, target)` 先订阅再读取首次快照并同步应用。失败时释放订阅。已经绑定、仍在更新时再次绑定，或应用首份快照时解除绑定，`bind` 都返回 `INVALID_STATE`。
- 写入线程可以直接执行更新。已挂载控件的公共方法会把修改交给 UI 线程。并发写入和回调内的写入可以合并更新，[模型](../../../model/docs/zh/README.md) 仍会保留有序的变更记录。
- 两种绑定的 `applied_revision()` 均报告上次成功应用的快照版本。开始绑定时归零，解绑后保留最后的结果。始终报告版本零的模型也返回零。
- `active()` 表示绑定是否接受通知。`last_error()` 返回最近一次读取或更新错误。成功更新会清除错误。
- `unbind()` 和析构会等待已经开始的更新。工作线程可能正在等窗口线程时，请在应用线程解绑。允许目标在回调内自行解绑，须等当前回调返回才能重新绑定或销毁绑定、目标和模型。控件也须存活到更新结束。仍然存活的控件脱离窗口后可以继续接收更新，并重新挂载到其他窗口。
