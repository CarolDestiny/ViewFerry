# 主机授权点击与 Agent 查询

[English](../observation_interaction.md) · **简体中文**

[交互示例](../../../examples/docs/zh/README.md)让本地用户、控制端进程和脚本 Agent 调用同一份 `Button::on_click`。应用逻辑在主机执行。观察者通过[只读增量流](observation_read_only.md)或重新查询看到有权查看的结果。只有请求方收到自己的回执。

## 主机配置权限

1. 在请求报文之外确认连接身份。示例由主机创建子进程，双方核对管道对端的进程 ID。给每个调用方分配在窗口存续期间唯一的非零 `InteractionAccess::client`，重连沿用同一身份。主机进程重启后丢弃未决请求，窗口标识只在进程内有效。
2. 将 `connection` 设为 `OPEN` 并开启 `policy.sharing_enabled`。默认拒绝访问。将允许共享的挂载标识放进 `policy.visible_controls`。空列表会共享**所有控件**，包括以后挂载的控件。重建控件树所需的祖先也会出现在快照中。使用 `hidden_properties` 移除敏感字段。完整日志保留在主机。
3. `VIEWER` 只能查询。为 `CONTROLLER` 和 `AGENT` 在 `click_targets` 显式列出可点击按钮。授权列表为空时不能点击任何按钮。若限定了共享范围，按钮还须直接列在共享列表中。`forbidden_actions` 优先。当前不开放焦点和编辑操作。
4. 每次请求都给 [`MainWindows::interact`](../../../source/main_windows/docs/zh/README.md#interact) 传入当前授权，查回执时同样要校验。协议中没有角色、授权、客户端 ID 或连接状态。这些值均由主机决定。控件树变更后刷新共享列表中的标识。连接断开后停止接收新请求，已经开始执行的回调可能在断线后完成。

`InteractionAccess::clicks_enabled` 可以借用一个主机持有的 `std::atomic<bool>`。
指针在调用期间保持不变，指向的开关至少存活到调用返回。窗口线程在处理每次请求时读取开关，
因此已经排队的请求也会看到撤权。值为 `false` 时，查询仍返回过滤后的控件树，
可点击列表为空，调用和回执查询返回 `DENIED`。空指针保留原有静态授权规则。
关闭权限不会中断已经获准执行的回调。此开关不进入线路报文。

本机示例使用 Windows 管道。[任务站](../../../examples/docs/zh/remote_station.md)通过可选的双向 TLS 传输同样的 VFIA 请求。身份映射和权限均由主机提供。

## 查询和调用

默认的 `InteractionRequest` 请求一份过滤后的 `SNAPSHOT`。每个控件的 `type` 表示角色，共享的 `text` 作为名称，`properties` 描述状态。名称为空、缺失、被隐藏或重名时，`find_unique` 返回零。`can_click` 查询允许的动作。即使客户端刚查询过，主机也要重新检查。隐藏属性会移除它的值，可点击列表仍会体现按钮是否可用。需保密的控件应同时排除在共享列表和授权列表之外。

下例在主机侧使用可信授权和新的正序号，链接 `ViewFerry::main_windows`。[独立客户端](../../../examples/interaction/client.cpp)通过管道发送同样的请求字段。

```cpp
#include <view_ferry/main_windows.hpp>

view_ferry::ErrorCode run_once(view_ferry::MainWindows& host,
                               const view_ferry::InteractionAccess& grant,
                               std::uint64_t sequence,
                               view_ferry::InteractionResult& reply) {
    using namespace view_ferry;
    InteractionResult state;
    const auto error = host.interact(grant, {}, state);
    if (error != ErrorCode::SUCCESS) {
        return error;
    }
    const auto id = state.find_unique("button", "Record approval");
    if (!state.can_click(id)) {
        return ErrorCode::INVALID_STATE;
    }
    InteractionRequest request;
    request.kind = InteractionKind::INVOKE;
    request.window = state.snapshot.window;
    request.identity = id;
    request.expected_revision = state.snapshot.revision;
    request.sequence = sequence;
    request.action = "click";
    return host.interact(grant, request, reply);
}
```

先检查 `ErrorCode`，再检查响应状态。窗口线程校验窗口、挂载标识、观察修订号、角色、授权、策略、动作和参数。当前仅支持参数为空的 `click`。按钮须实际挂载，按钮及其各级父控件均须可见、启用。主机可在顶级窗口隐藏时运行，禁用顶级窗口则会阻止点击。

主机先记录一条 `ACTION`，随后在不持有观察锁的情况下调用业务回调。本地和两种远端来源均使用同一 UI 线程，事件中可区分来源。远端不会合成按键、鼠标或焦点事件。回调引起的属性变更排在点击记录之后。结果修订号是回调返回时的主机游标，包含期间发生的其他变更。`APPLIED` 表示回调已经返回。异步任务的完成情况要看应用状态。

## 丢失回执与执行顺序

每个客户端在同一扇窗口上使用严格递增的序号。每次提交一个动作，确认前保留所有原始字段。如果应答丢失，重连后只把 `kind` 改成 `RECEIPT`，查询本身不会点击按钮。主机会重新检查授权。每个实际操作过的客户端在内存中保留一份定长回执，直到下一次成功操作覆盖它或窗口运行时销毁。拒绝请求不会占用回执。改变操作意图时使用新序号。

| 状态 | 含义和处理 |
| --- | --- |
| `SNAPSHOT` | 根据过滤后的状态和可点击目标查找控件。 |
| `APPLIED` | 已执行。完全相同的重试返回原来的两项修订号，不会再次触发回调。 |
| `PENDING` | 原回调仍在执行，稍后查回执。 |
| `UNKNOWN` | 没有匹配的回执，或已被后续操作覆盖。先核对业务状态，再决定是否发起新动作。较旧的序号不能再次执行。 |
| `CONFLICT` | 相同序号对应不同请求内容或来源，需核对原操作。 |
| `STALE` | 观察修订号已过期，刷新后重新判断。 |
| `UNAVAILABLE` | 窗口或目标不匹配、按钮不可用，或当前正在执行回调而无法嵌套调用。 |
| `DENIED` | 当前授权、连接、角色或动作不满足要求。 |
| `INVALID_REQUEST` | 检查请求结构和动作参数。 |

传输失败不能说明操作是否已经执行。结果未确认时，不可自动换新序号重试。主机重启后由应用核对业务状态。窗口日志和回执都保存在内存中，回执数量随实际操作过的客户端数量增长。

## VFIA v1 报文

[跨平台编解码器](../../../source/observation/include/view_ferry/observation_interaction_wire.hpp)使用小端整数。公共头为 8 字节，依次存储 ASCII `VFIA`、`u16` 版本 1、`u8` 方向（1 请求，2 响应）以及 `u8` 类型或状态。取值见[公共枚举](../../../source/observation/include/view_ferry/observation_interaction.hpp)。完整报文上限为 16 MiB 加 28 字节。Windows 管道另外添加 4 字节长度前缀。VFIA 与 VFRO 只读端点相互独立。

| 报文 | 正文各字段的顺序 |
| --- | --- |
| `QUERY` | 无正文。C++ 请求的数字字段为零，字符串为空。 |
| `INVOKE` 或 `RECEIPT` | 四个 `u64` 依次表示序号、窗口、期望修订号和目标。两个 `u16` 表示字节长度，再放动作名与参数。 |
| 所有响应 | 三个 `u64` 依次为序号、动作修订号、结果修订号。只有 `APPLIED` 的两个修订号非零。 |
| `SNAPSHOT` 扩展 | `u32` 快照帧长度、`u32` 目标数量、完整的 [VFOB 快照](observation_wire.md)，随后每个获准按钮占用一个 `u64`，标识不得重复。 |

动作名匹配 `[A-Za-z_][A-Za-z0-9_]*`，最长 64 字节。编解码器允许的 UTF-8 参数上限为 256 字节。一次点击请求为 49 字节，回执为 32 字节，均不含管道前缀。格式错误的报文不会分派给窗口。编解码失败时输出保持原值。

[协议测试](../../../source/observation/test/interaction_wire.cpp)覆盖边界和协议隔离。[窗口测试](../../../source/main_windows/test/interaction.cpp)覆盖回调、授权、竞争与关闭。
