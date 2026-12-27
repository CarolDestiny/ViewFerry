# 远程只读分页

[English](../README.md) · **简体中文**

应用实现 [`RemoteChannel`](../../include/view_ferry/remote_channel.hpp)，
通过已连接且获得授权的传输通道交换带长度边界的记录。
[分页接口](../../include/view_ferry/remote_view.hpp)沿用
[VFRO 和 VFOB 记录](../../../../docs/protocol/zh/observation_read_only.md)，
传输窗口状态及其变化。同一时间由一个调用方独占通道和会话。
链接 `ViewFerry::remote`，并包含 `<view_ferry/remote_view.hpp>`。

## 会话流程

1. 查看端用 `remote_send_message` 发送 VFRO `HELLO`。如果持有可用的
   快照，可以在 HELLO 中携带上次确认的游标。首次使用时，将
   `state.window` 设为 `OBSERVATION_ROOT`，并发送全新的 HELLO。
   应用在准备共享分页前先验证远端身份及请求的窗口权限。
2. 主机按共享策略和游标准备 `ObservationTransportPage`，通过
   `remote_publish_page` 发送描述和数据批次。匹配的 `APPLIED` 确认该页
   游标。匹配的 `RESYNC` 请求重新连接，处理方式见下文。
3. 查看端向 `remote_receive_page` 传入活跃会话 ID。每次连接的第一页
   传零，从保留的快照续传时也是如此。接口验证整个批次，所有变更应用成功后
   才替换旧状态。调用方记录返回的会话 ID 并用于后续分页。将状态应用到
   查看窗口后，重新构造一条 `APPLIED`，携带相同的会话、窗口及修订，再发送。
4. 没有变化的 `CHANGES` 只携带当前游标，没有数据记录。查看端可直接确认，
   无需重建窗口。`FINISH` 必须匹配活跃会话和最新已应用的游标。主机用
   `remote_send_message` 发送，查看端用 `remote_receive_page` 接收，
   保留快照，并可在退出前回复匹配的 `APPLIED`。

## 恢复与上限

遇到可恢复的修订缺口时，查看端在原有时间预算内发送匹配的 `RESYNC`。
发送成功时返回 `INVALID_STATE`，保留上一份状态及输出描述。
查看端关闭该通道，并在下一次连接发送全新的 HELLO。主机收到匹配的
RESYNC 后结束旧会话，为新会话准备一份全新快照。查看端可以继续显示旧状态，
直到新的快照准备完毕。

格式错误、意外游标、回执不匹配或超过批次上限时返回 `PROTOCOL_ERROR`。
合法的会话拒绝返回 `PEER_REJECTED`。调用方给出的消息或分页封装不合法时，
会在发送前返回 `INVALID_ARGUMENT`。传输和分配错误保留原错误码。如果一次
失败发生在分页传输的中途，重试前关闭该通道。

单条记录最多 `REMOTE_MAX_RECORD_BYTES`（16 MiB 载荷加 28 字节 VFOB 帧头）。
每页最多包含 1024 条数据记录、64 MiB 完整 VFOB 记录。同一页的全部 I/O
共用一个单调时钟的截止时间，其中包含发送端等待回执，也包含接收端发送
RESYNC。超时参数为零时不会进行 I/O。已收到的批次会同步完成解码和状态应用。
失败时保留输出参数的原值。

通道实现负责身份验证、加密、端点策略、消息边界及套接字或管道的生命周期。
分页接口负责校验只读协议，具体窗口选择、授权和会话生命周期由调用方管理。
