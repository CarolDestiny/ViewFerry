# 远程只读分页

[English](../README.md) · **简体中文**

应用实现 [`RemoteChannel`](../../include/view_ferry/remote_channel.hpp)，
通过已连接且获得授权的传输通道交换带长度边界的记录。
[分页接口](../../include/view_ferry/remote_view.hpp)沿用
[VFRO 和 VFOB 记录](../../../../docs/protocol/zh/observation_read_only.md)，
传输窗口状态及其变化。同一时间由一个调用方独占通道和会话。
链接 `ViewFerry::remote`，并包含 `<view_ferry/remote_view.hpp>`。

## API 索引

| 接口 | 用途 |
|---|---|
| [`RemoteChannel`](#remotechannel) | 记录传输 |
| [`remote_send_message`](#remote_send_message) | 发送 VFRO 记录 |
| [`remote_receive_message`](#remote_receive_message) | 接收 VFRO 记录 |
| [`remote_publish_page`](#remote_publish_page) | 发布分页并接收回执 |
| [`remote_receive_page`](#remote_receive_page) | 接收并应用分页 |

### `RemoteChannel`

```cpp
class RemoteChannel {
public:
    virtual ~RemoteChannel() noexcept = default;
    virtual ErrorCode send(const std::vector<std::uint8_t>& record,
                           unsigned timeout_ms) noexcept = 0;
    virtual ErrorCode receive(std::vector<std::uint8_t>& record,
                              unsigned timeout_ms) noexcept = 0;
};
```

应用在已连接的通道中实现这两个方法。每次调用成功时，应在
`timeout_ms` 毫秒内传输一条完整记录。接收端在分配缓冲区前拒绝空记录和
超过 `REMOTE_MAX_RECORD_BYTES` 的长度。上限为 16 MiB 载荷加 28 字节
VFOB 帧头。待发送记录超出这一范围时可返回 `INVALID_ARGUMENT`。
收到无效记录长度时返回 `PROTOCOL_ERROR`。

`receive` 仅在返回 `SUCCESS` 时替换 `record`。失败时调用方的向量
保留原值，包括收了一部分记录后超时或断线的情况。此时部分字节可能已在通道
上发送或读走，重试前应关闭未完成的通道。

### `remote_send_message`

```cpp
ErrorCode remote_send_message(RemoteChannel& channel,
                              const ObservationReadOnlyMessage& message,
                              unsigned timeout_ms) noexcept;
```

编码并发送一条控制消息，例如 `HELLO`、`APPLIED` 或 `FINISH`。
本地消息不合法时，在发送前返回 `INVALID_ARGUMENT`。传输和分配错误
保留原错误码。接口仅在调用期间借用输入消息。

### `remote_receive_message`

```cpp
ErrorCode remote_receive_message(RemoteChannel& channel,
                                 ObservationReadOnlyMessage& message,
                                 unsigned timeout_ms) noexcept;
```

接收并解码一条控制消息。VFRO 数据不合法时返回 `PROTOCOL_ERROR`。
格式有效的消息由调用方按当前会话解释，其中包括会话拒绝消息。失败时保留
`message` 的原值。

### `remote_publish_page`

```cpp
ErrorCode remote_publish_page(RemoteChannel& channel,
                              const ObservationReadOnlyMessage& offer,
                              const ObservationTransportBatch& batch,
                              ObservationReadOnlyMessage& reply,
                              unsigned timeout_ms) noexcept;
```

检查本地分页描述和数据帧封装，发送完整批次后等待一条回执。只有收到会话、
窗口及修订都匹配的 `APPLIED` 或 `RESYNC` 才返回 `SUCCESS`。
主机收到 `APPLIED` 后推进确认游标。收到匹配的 `RESYNC` 时，新建连接
并准备一份快照。本地分页封装不合法时，在发送前返回 `INVALID_ARGUMENT`。
意外回执返回 `PROTOCOL_ERROR`，匹配的会话拒绝返回 `PEER_REJECTED`。
失败时保留 `reply` 的原值。

### `remote_receive_page`

```cpp
ErrorCode remote_receive_page(RemoteChannel& channel,
                              std::uint64_t active_session,
                              ObservationSnapshot& state,
                              ObservationReadOnlyMessage& offer,
                              unsigned timeout_ms) noexcept;
```

传入活跃会话 ID。每次连接的第一页传零。没有保存的快照时，将
`state.window` 设为 `OBSERVATION_ROOT`。成功后，`offer` 保存收到的
控制消息，`state` 保存完整应用本页后的状态。空 `CHANGES` 或合法的
`FINISH` 会保留原状态。调用方应先绘制更新后的状态，再发送 `APPLIED`。

失败时同时保留 `state` 和 `offer` 的原值。发现可恢复的修订缺口时发送
匹配的 `RESYNC`，发送成功后返回 `INVALID_STATE`，发送失败则返回发送
错误。会话拒绝返回 `PEER_REJECTED`。数据帧封装不合法、意外消息或游标
不匹配时返回 `PROTOCOL_ERROR`。

## 绘制后确认示例

先授权并连接通道，构造 `ObservationView`，再发送 `HELLO`。
首次调用下方函数时传入零作为活跃会话 ID。成功后用 `offer.session`
更新下一次调用的活跃会话 ID。收到并确认 `FINISH` 后退出接收循环。
若绘制或确认失败，关闭通道，再以新快照恢复。该示例同时链接
`ViewFerry::remote` 和 `ViewFerry::observation_view`。

```cpp
#include <cstdint>
#include <view_ferry/observation_view.hpp>
#include <view_ferry/remote_view.hpp>

view_ferry::ErrorCode draw_next_page(
    view_ferry::RemoteChannel& channel, view_ferry::ObservationView& view,
    std::uint64_t active_session, view_ferry::ObservationSnapshot& state,
    view_ferry::ObservationReadOnlyMessage& offer) noexcept {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr unsigned TIMEOUT_MS = 4000;

    auto status = remote_receive_page(channel, active_session, state, offer,
                                      TIMEOUT_MS);
    if (status != OK) {
        return status;
    }
    if (offer.width) {
        status = view.set_size(offer.width, offer.height);
        if (status != OK) {
            return status;
        }
    }
    if (offer.kind != ObservationReadOnlyKind::FINISH) {
        status = view.apply(state);
        if (status != OK) {
            return status;
        }
    }
    try {
        ObservationReadOnlyMessage reply;
        reply.kind = ObservationReadOnlyKind::APPLIED;
        reply.session = offer.session;
        reply.window = offer.window;
        reply.revision = offer.revision;
        return remote_send_message(channel, reply, TIMEOUT_MS);
    } catch (...) {
        return ErrorCode::OUT_OF_MEMORY;
    }
}
```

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
