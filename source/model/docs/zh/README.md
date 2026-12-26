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

## 更新或删除快照中的行

```cpp
ErrorCode MutableItemModel::update_if_revision(std::size_t index,
                                               const ModelItem& item,
                                               ModelRevision expected,
                                               ModelChange& change) noexcept;
ErrorCode MutableItemModel::remove_if_revision(std::size_t index,
                                               ModelRevision expected_revision,
                                               ModelChange& change) noexcept;
```

提交编辑或删除时，使用同一次 `snapshot()` 得到的行号和修订号。`MutableItemModel` 在同一把锁内
检查预期修订号并提交变化。修订号不匹配时返回 `INVALID_STATE`，即使变化发生在其他行。
重试前应读取新快照，按稳定键重新定位目标行。只读取新的修订号无法验证旧行号。
修订号匹配但行号无效时返回 `MODEL_INDEX_OUT_OF_RANGE`。

实际修改或删除成功后生成一条修订，并在解锁后通知观察者。`remove_if_revision()` 记录 `REMOVE`，
且 `change.count == 1`。更新内容与原行相同且修订号匹配时也会成功，此时 `change.count == 0`，不会
增加历史记录或发送通知。调用失败时，`change`、模型数据和历史保持原值。原有的 `update()` 和
`remove()` 仍操作该行号当前对应的条目。

## 变更与取消

- 一次逻辑修改产生一次修订。重复写入相同值不增加修订号。`changes_since()` 按序返回变更元数据，不保留各版本的完整值。当前历史记录没有容量上限。内置模型和 `ModelChangeSource` 从指定修订之后直接读取。输出向量容量足够时，读取最近 `k` 条只复制这 `k` 条，并复用原有存储。传入当前修订号时结果为空，传入超前的修订号返回 `INVALID_ARGUMENT`。读取失败时保持原有输出。
- 内置模型的写入线程在解锁后同步通知观察者。多个写入线程可能同时调用同一个观察者，并发写入和回调内重入写入都可能让通知乱序。用快照读取现值，用变更历史获取有序记录。
- 内置模型传给回调的变更副本在本次回调期间保持稳定。如果外层写入和重入写入都需要保留各自的结果，分别使用独立的输出对象。
- `ModelSubscription::reset()` 阻止新回调并等待其他线程上已经开始的回调结束。允许回调自行取消订阅，此时必须等当前调用栈退出后再销毁观察者。取消时不持有模型锁。避免在回调依赖的线程上等待回调完成。
- 每个订阅令牌由一个所有者管理，串行执行替换、移动、重置和销毁。观察者须存活到取消完成。销毁模型前先停止调用并等待回调返回。内置模型销毁后，仍持有的订阅令牌失效。

## 自定义模型订阅

每个 `ValueModel` 或 `ItemModel` 可以持有一个 `ModelChangeSource`。应用自己保存数据，将 `subscribe`、`revision` 和 `changes_since` 转给它。[C++11 安装包接入示例](../../../../toolchain/installed_consumer/custom_model.cpp)展示了连接 `ValueBinding` 的计数器，以及供 `ListView`、`Menu` 和 `ComboBox` 共用的单行可编辑模型。

```cpp
ErrorCode ModelChangeSource::subscribe(ModelObserver& observer,
                                       ModelSubscription& token) noexcept;
ErrorCode ModelChangeSource::record(ModelChange& change) noexcept;
ErrorCode ModelChangeSource::notify_through(ModelRevision revision) noexcept;
ModelRevision ModelChangeSource::revision() const noexcept;
ErrorCode ModelChangeSource::changes_since(
    ModelRevision after, std::vector<ModelChange>& result) const noexcept;
```

先完成可能失败的准备工作。以下片段假定已确认输入是整数。用同一把模型锁保护读取、修订查询和写入。持锁时跳过相同值，调用 `record` 后用不会失败的赋值或交换提交数据。解锁后把本次修订号传给 `notify_through`。

```cpp
ModelChange next;
next.kind = ModelChangeKind::VALUE;
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (value_ == value.integer_value) {
        next.revision = changes_.revision();
        change = next;
        return ErrorCode::SUCCESS;
    }
    next.count = 1;
    const auto status = changes_.record(next);
    if (status != ErrorCode::SUCCESS) {
        return status;
    }
    value_ = value.integer_value;
    change = next;
}
return changes_.notify_through(next.revision);
```

- `record` 保存变更元数据并从 1 开始分配修订号，不调用观察者。未知类型或除 `RESET` 外数量为零的记录返回 `INVALID_ARGUMENT`。失败时保持输入和历史不变。修订号耗尽返回 `MODEL_REVISION_EXHAUSTED`。分配失败返回 `OUT_OF_MEMORY`。没有记录或内部状态分配失败时，`revision` 返回 0。
- `notify_through` 允许按序投递截至指定修订号的所有通知。首个派发线程在锁外依次调用观察者。并发写入和回调内写入可以先返回，由当前派发线程继续通知。重复或过期请求成功返回，不重复投递。只能通知已经完成并释放模型锁的修订。
- `changes_since` 返回指定修订之后的所有记录，包括待投递的记录。这两个操作遇到超前的修订号均返回 `INVALID_ARGUMENT`。历史读取失败时输出保持原值。历史记录随模型存活，不设容量上限。
- 订阅时不要持有模型锁。替换令牌时先取消旧订阅，分配失败后令牌可能为空。观察者只接收注册之后记录的变化，建议先订阅再获取初始快照。回调中的取消规则见上文。销毁通知源前停止所有调用并等待回调结束。销毁后仍持有的令牌失效。
