# ViewFerry 模型模块

模型模块为控件提供线程安全、带 revision 的数据合同。
`ValueModel` 表示一个可编辑或只读的值。`ItemModel` 表示选择控件、列表控件和菜单控件使用的有序项目。

`MutableValueModel` 和 `MutableItemModel` 提供内置的可编辑实现。成功的修改会推进单调递增的 revision，并在释放模型锁后通知订阅者。调用订阅的 `reset()` 后不会开始新的回调。已经开始执行的回调要求调用方保证观察者一直存活到回调返回。

`ValueModel::revision()` 和 `ItemModel::revision()` 返回当前模型状态的 revision。内置可编辑模型会在与快照操作相同的互斥量下读取该值。已有自定义模型仍然保持源码兼容，基类方法在被覆写前返回零。

该模块只依赖 `ViewFerry::error`，不依赖后端或 UI 线程。控件负责把模型变化投递到所属 UI 线程，也可以合并等待重绘的请求。

计划中的值绑定合同见 [模型绑定合同](model_binding.md)。

详细阶段计划见 [控件库计划](../../../../docs/plans/zh/control_library.md)。
