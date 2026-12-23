# 值绑定

`ViewFerry::ValueBinding` 把 `ValueModel` 连接到独立于后端的
`ValueBindingTarget`。目标对象可以进入控件所属的 UI 队列，绑定模块的公共头文件不暴露
Win32 或 Direct2D 类型。

绑定先读取初始值，再订阅模型，然后读取第二份快照，只应用更新的非零 revision。
`unbind()` 会停用新任务、重置模型订阅，并等待已经进入绑定的回调结束。绑定要求模型和目标
对象在绑定期间保持存活。
