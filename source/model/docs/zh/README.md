# ViewFerry 模型

**简体中文** · [English](../README.md)

[公共接口](../../include/view_ferry/model.hpp) · [模型绑定](model_binding.md) · `ViewFerry::model`

`MutableValueModel` 保存单个带类型的值。`MutableItemModel` 保存有序的条目，每个条目有键、文本和启用标记。两者都允许工作线程读写，在调用观察者前释放模型锁，并在内存中保留变更记录。

## 读取一致的版本

```cpp
ErrorCode ValueModel::snapshot(ModelValue& value, ModelRevision& revision) const noexcept;
ErrorCode ItemModel::snapshot(std::vector<ModelItem>& items, ModelRevision& revision) const noexcept;
```

使用完整条目类型时包含 [item_model.hpp](../../include/view_ferry/item_model.hpp)。成功时一次返回数据和对应修订号。内置模型在同一把锁下复制两者。读取失败时两个输出参数都保持原值，分配失败返回 `OUT_OF_MEMORY`。

自定义模型可以覆写 `snapshot()`。默认实现比较读取前后的 `revision()`，最多尝试四次。持续写入导致无法获取一致结果时返回 `INVALID_STATE`。总是返回零的自定义模型需要自行保证一致性。虚接口变更后需要重新构建使用方。

## 变更与取消

- 一次逻辑修改产生一次修订。重复写入相同值不增加修订号。`changes_since()` 按序返回变更元数据，不保留各版本的完整值。当前历史记录没有容量上限。
- 写入线程在解锁后同步通知观察者。多个线程可能并发或乱序进入回调。用快照读取现值，用变更历史获取有序记录。
- `ModelSubscription::reset()` 阻止新回调并等待其他线程上已经开始的回调结束。允许回调自行取消订阅，此时必须等当前调用栈退出后再销毁观察者。取消时不持有模型锁。避免在回调依赖的线程上等待回调完成。
- 每个订阅令牌由一个所有者管理，串行执行替换、移动、重置和销毁。观察者须存活到取消完成。销毁模型前先停止写入线程。
