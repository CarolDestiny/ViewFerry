# 值绑定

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

## 更新与生命周期

- `bind(model, target)` 先订阅再读取首次快照并同步应用。失败时释放订阅。已经绑定或仍在更新时再次绑定会返回 `INVALID_STATE`。
- 写入线程可以直接执行更新。已挂载控件的公共方法会把修改交给 UI 线程。并发写入和回调内的写入可以合并更新，[模型](../../../model/docs/zh/README.md) 仍会保留有序的变更记录。
- `active()` 表示绑定是否接受通知。`last_error()` 返回最近一次读取或更新错误。成功更新会清除错误。
- `unbind()` 和析构会等待已经开始的更新。工作线程可能正在等窗口线程时，请在应用线程解绑。允许目标在回调内自行解绑，须等当前回调返回才能重新绑定或销毁绑定、目标和模型。控件也须存活到更新结束。仍然存活的控件脱离窗口后可以继续接收更新，并重新挂载到其他窗口。
