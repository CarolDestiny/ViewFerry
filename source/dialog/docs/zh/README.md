# Dialog 合同

`ViewFerry::Dialog` 定义由 `MainWindows` 运行时拥有的窗口生命周期。Dialog 保存对 owner
的借用引用。owner 必须比 Dialog 更久，销毁任意一方前都必须完成 join。

`MODELESS` 打开窗口后立即返回。`MODAL` 打开同一种窗口，但从非 owner 线程调用 `open()`
时会等待关闭结果。在 owner UI 线程调用时，如果等待会重新进入同一个消息循环，则返回
`SELF_JOIN`。

`close()` 从调用方看是同步的。它把关闭请求排入 owner UI 线程，记录结果，并在该线程执行
`on_close()`。`join()` 等待 Dialog 运行时结束，可以重复调用。关闭中的 Dialog 拒绝新的
内容和动作请求。

第一版实现需要先明确以下生命周期边界，再增加标准按钮和结果辅助方法。

当前模块实现了与后端无关的生命周期和结果状态，没有创建第二个原生 HWND。在
MainWindows 暴露通用 UI 命令回调接口之前，`on_open()` 和 `on_close()` 会在调用对应
Dialog 操作的线程执行。

- `construct()` 绑定一个 owner 和一种模式。打开的 Dialog 再次 construct 返回 `INVALID_STATE`。
- Dialog 已打开时，`open()` 可以保持幂等。关闭后再次 open 返回 `INVALID_STATE`。
- `close()` 可以从 owner 回调中调用，并且必须复用现有排队请求边界。
- `result()` 失败时保持输出不变，没有结果前返回 `INVALID_STATE`。
- `join()` 不销毁 owner 窗口，也不会在调用方线程执行应用回调。

模态策略、焦点限制和远程 agent 访问继续由 host 策略决定。Dialog 代码只暴露生命周期和
结果状态。
