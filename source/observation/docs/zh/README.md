# Observation 接口

[English](../README.md) · **简体中文**

`view_ferry::ObservationHost` 是与平台无关的进程内窗口状态源。`view_ferry::ObservationReplica` 应用快照和连续变化，不调用业务回调。

| 头文件 | 命名空间 | CMake 目标 |
| --- | --- | --- |
| [`<view_ferry/observation.hpp>`](../../include/view_ferry/observation.hpp) | `view_ferry` | [`ViewFerry::observation`](../../CMakeLists.txt) |
| [`<view_ferry/observation_wire.hpp>`](../../include/view_ferry/observation_wire.hpp) | `view_ferry` | [`ViewFerry::observation`](../../CMakeLists.txt) |
| [`<view_ferry/observation_session.hpp>`](../../include/view_ferry/observation_session.hpp) | `view_ferry` | [`ViewFerry::observation`](../../CMakeLists.txt) |
| [`<view_ferry/observation_transport.hpp>`](../../include/view_ferry/observation_transport.hpp) | `view_ferry` | [`ViewFerry::observation`](../../CMakeLists.txt) |
| [`<view_ferry/observation_read_only.hpp>`](../../include/view_ferry/observation_read_only.hpp) | `view_ferry` | [`ViewFerry::observation`](../../CMakeLists.txt) |
| [`<view_ferry/observation_pipe.hpp>`](../../include/view_ferry/observation_pipe.hpp) | `view_ferry` | [`ViewFerry::observation`](../../CMakeLists.txt) |
| [`<view_ferry/observation_interaction.hpp>`](../../include/view_ferry/observation_interaction.hpp) | `view_ferry` | [`ViewFerry::observation`](../../CMakeLists.txt) |
| [`<view_ferry/observation_interaction_wire.hpp>`](../../include/view_ferry/observation_interaction_wire.hpp) | `view_ferry` | [`ViewFerry::observation`](../../CMakeLists.txt) |

## 主机授权的交互

`InteractionAccess` 由主机独立提供，默认拒绝访问。`InteractionRequest` 只能请求查询、调用或回执。`InteractionResult::find_unique(role, name)` 返回过滤后唯一匹配的控件标识，未找到或重名时返回零。`can_click(identity)` 检查当前快照中是否允许点击。实际执行时 [`MainWindows::interact`](../../../main_windows/docs/zh/README.md#interact) 会重新检查权限和修订号。

`InteractionAccess::clicks_enabled` 可以借用一个主机持有的 `std::atomic<bool>`。
指针在调用期间保持不变，指向的开关至少存活到调用返回。窗口线程在处理每次请求时读取开关，
因此已经排队的请求也会看到撤权。值为 `false` 时，查询仍返回过滤后的控件树，
可点击列表为空，调用和回执查询返回 `DENIED`。空指针保留原有静态授权规则。
关闭权限不会中断已经获准执行的回调。此开关不进入线路报文。

`interaction_encode_request`、`interaction_decode_request`、`interaction_encode_result` 和 `interaction_decode_result` 均为同步 `noexcept` 函数，返回 `ErrorCode`。输入只在调用期间借用，输出由调用方持有。无效消息返回 `INVALID_ARGUMENT`，分配失败可以返回 `OUT_OF_MEMORY`，出错时保留原输出。详见 [VFIA 协议、示例及重试规则](../../../../docs/protocol/zh/observation_interaction.md)。下文的进程内 `observation_session_execute_action` 不管理窗口回执。

## 跨进程只读查看

Windows 主机通过 [`MainWindows::observation_prepare_page`](../../../main_windows/docs/zh/README.md) 准备过滤后的批次，第二个进程用 [ObservationView](../../../observation_view/docs/zh/README.md) 重建控件。`observation_read_only.hpp` 是可移植的控制消息接口。`observation_pipe.hpp` 只在 Windows 提供端点。握手、能力、权限、错误码、重连和超时见[版本 1 协议](../../../../docs/protocol/zh/observation_read_only.md)。[双进程示例](../../../../examples/docs/zh/README.md)支持按实际收发记录[测量字节数](../../../../docs/measurements/zh/r7_read_only.md)。

## 模型

每次挂载获得主机分配的 `ObservationIdentity`。`OBSERVATION_ROOT` 表示顶级父级。主机对每次接受的新增、移除、属性变化或动作记录递增 `ObservationRevision`。

`ObservationSnapshot` 包含某个版本的完整控件列表。`ObservationChange` 携带来源窗口身份并描述一次已提交的变化。动作记录与业务逻辑随后可能产生的属性变化分开保存。

`ObservationReplica::apply_snapshot()` 替换本地状态，并接受快照之后的下一个版本。`apply_change()` 会先拒绝不匹配的来源窗口，再接受下一个连续版本。已经处理过的旧版本会被忽略。缺口、未知目标、重复身份或无效父级返回 `INVALID_STATE`，并保持副本不变。

`ObservationHost::subscribe(snapshot, cursor)` 会在一次操作中复制快照和精确的版本游标。调用方随后可以使用 `changes_since(cursor, result)`，并连续应用返回的每个变化。主机会在自身生命周期内保留这些变化，因此调用方完成交接期间发生的变化仍然可用。

### 分批读回固定范围

```cpp
ErrorCode ObservationHost::read_page(ObservationCursor after, std::size_t limit,
                                     ObservationPage& result,
                                     ObservationRevision through = 0) const noexcept;
```

以读者已应用的快照中的窗口标识和修订号为起点。首次读取会在主机锁内确定这轮的截止修订。后续传入 `page.through`，即使后台持续写入也能读完这轮。下一轮从 `page.next` 开始，重新传入 `through = 0`。

```cpp
view_ferry::ErrorCode catch_up(const view_ferry::ObservationHost& host,
                              view_ferry::ObservationReplica& replica,
                              view_ferry::ObservationCursor& applied) noexcept {
    using namespace view_ferry;
    ObservationPage page;
    do {
        const auto status = host.read_page(applied, 1000, page, page.through);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        for (const auto& change : page.changes) {
            const auto result = replica.apply_change(change);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            applied.revision = change.revision;
        }
    } while (page.has_more());
    return ErrorCode::SUCCESS;
}
```

- `changes` 最多包含 `limit` 条连续变化，起点不含 `after.revision`，终点包含 `through`。`next` 指向返回的最后一条记录，空结果时与 `after` 相同。`has_more()` 只描述本轮范围。调用方应在每条记录应用成功后再推进游标，失败时从已应用的位置重试。
- 数量上限为零、缺少窗口标识、请求未来修订或区间倒置时，返回 `INVALID_ARGUMENT`。其他窗口的游标返回 `INVALID_STATE`，分配失败返回 `OUT_OF_MEMORY`。错误不改变输出。进程重启后需要重新取得快照。
- 上限按条目计数，长字符串仍会占用相应内存。读取不会裁剪主机历史。结果归调用方所有，并发读取请各用一个结果对象。此接口返回未经过滤的本地历史，向外部查看端提供数据时应使用带主机策略的传输发布者。

### 回放与并发

`ObservationHost::snapshot_at(revision, result)` 会根据保留的变化日志重建历史快照。这个操作在主机锁内完成，未来版本返回 `INVALID_ARGUMENT`。

`ObservationHost` 使用内部互斥量串行化公开操作。同一个主机上的并发读写会得到各自一致的结果，
获准变化仍按主机加锁顺序获得连续版本。`ObservationReplica` 也为 `apply_snapshot()`、`apply_change()`、
`snapshot()` 和 `revision()` 提供同样的保护。所有调用完成前，两个对象都必须保持存活。
副本的并发变化仍须按连续版本到达，因为模型会拒绝缺口。

模块只保存逻辑身份和值，不保存指针、HWND、设备资源或回调。它是进程内模型，不决定线上编码或传输方式。

第一版传输边界记录在[观察线路封装](../../../../docs/protocol/zh/observation_wire.md)中。[观察会话边界](../../../../docs/protocol/zh/observation_session.md)说明主机／观察者握手、重连决定和不支持控件策略。这些文档定义带版本的帧头和会话规则，不为该模块加入传输依赖。

未来的连接级职责记录在[观察传输适配层边界](../../../../docs/protocol/zh/observation_transport.md)中。它把连接交付状态与主机模型分开，并把套接字选择留给后续实现。

`ObservationTransportConnection` 是第一个与传输方式无关的交付接口。调用方根据会话决定和已经编码的观察帧构造 `ObservationTransportBatch`。`begin()` 会在复制批次前校验决定、帧类型、窗口身份、完整的线协议封装和递增的修订号顺序。`send_next()` 每次向 `ObservationTransportSink` 交付一个完整帧。sink 失败时当前帧保持待发送状态，调用方可以重试同一帧或关闭连接。所有帧成功交付后连接从 `SYNCHRONIZING` 进入 `LIVE`，后续 `acknowledge()` 记录传输层确认的最高修订号。这个接口不选择 socket、管道、线程或重试策略。

确认成功后，`ObservationTransportConnection::make_resume_hello()` 会生成带有连接窗口和最高确认版本的会话 hello。新的发布者可以使用它，只请求之后的变化。连接还没有选定窗口时，该辅助函数返回 `INVALID_STATE`。

带诊断输出的 `send_next()` 重载会返回 `ObservationTransportSendResult`。`DELIVERED` 表示已经推进一帧但批次还有剩余，`COMPLETE` 表示批次已经进入 live，`RETRY_SAME_FRAME` 表示 sink 失败且当前帧仍待发送，`RECONNECT_REQUIRED` 表示连接尚未开始或已经关闭。结果还会报告待发送帧数量，同时保留原有错误码接口。

`begin()` 会把一个批次限制为最多 1,024 帧和 64 MiB 完整帧字节。限制在复制帧和解析线路封装之前执行，因此生产者会得到有界的 `INVALID_ARGUMENT`，不会在连接中无策略地增长待发送存储。

`metrics()` 返回与传输方式无关的统计，包括已交付帧和字节、重试次数以及被拒绝的批次数。它只描述当前连接对象，不代表网络吞吐率，也不包含传输开销。

### 准备一页传输数据

```cpp
ErrorCode ObservationTransportPublisher::prepare_page(
    const ObservationSessionHello& hello,
    const ObservationSessionAccessPolicy& policy,
    ObservationTransportPage& result,
    ObservationRevision through = 0) const noexcept;
```

查看端可能落后时，使用 `prepare_page`，传入主机共享策略以及上次确认的窗口标识和修订号。`through = 0` 时主机固定当前追赶终点。每批增量最多包含 1,024 个完整帧和 64 MiB 数据。主机在同一把锁下决定范围、检查大小、复制本批记录。释放锁后再编码。发布者不会执行业务动作。

- 通过 `page.decision` 通告本批，再发送 `page.batch`。通告的修订号是本批终点。收到匹配的确认后才推进游标。只要 `page.has_more()` 为真，下一次继续传入本地保存的 `page.through`。帧数未满也可能有下一批。
- 即使共享全部控件，发布者也会过滤隐藏字段。关闭共享时返回空快照。遇到隐藏变化，或指定了可见控件且控件树发生变化时，改发当前过滤快照。此时追赶终点重设为快照修订号，可能超过最初的截止修订。
- 更换查看端或分享策略时，清空确认游标和截止修订。选择的控件已不存在或标识重复时，返回 `INVALID_ARGUMENT`。开启共享后，空选择表示**全部**控件。
- 截止修订在未来或早于起点、可见载荷无效、单个帧超限时，返回 `INVALID_ARGUMENT`。分配失败返回 `OUT_OF_MEMORY`。失败不改变原输出。成功时也要检查是否为 `REJECTED`，此决定没有状态帧。
- `prepare` 保留单批约定。完整可见增量超过上限时返回 `INVALID_ARGUMENT`。它检查整个区间有无隐藏变化，无需先复制全部历史值。未指定策略的重载授予全部可见性。外部查看端应使用显式主机策略。

参见 [VFRO v1 握手](../../../../docs/protocol/zh/observation_read_only.md)和[传输测试](../../test/transport_pages.cpp)。`--byte-limits` 会分配大块属性值，单独执行，不加入默认 CTest。

### 载荷与线路帧

可复现的尺寸基线记录在[观察载荷测量](../../../../docs/measurements/zh/observation_payloads.md)中。文档把逻辑模型统计、编码载荷字节数、完整线路帧字节数和未来的传输开销分开记录。

`observation_wire_decode_header()` 会校验固定帧头，并在失败时保持输出不变。`observation_wire_validate_frame()` 还会检查声明的完整载荷是否存在。两个函数都会拒绝错误 Magic、版本、类型、保留标志、根窗口身份和超过 16 MiB 的载荷。空初始快照仍允许使用版本零。

`observation_wire_decode_snapshot()` 和 `observation_wire_decode_change()` 会在替换输出对象前校验帧类型、UTF-8 字符串、字段边界、身份和快照关系。它们不会调用业务回调。版本零只允许作为空快照开始，变化帧使用版本零时会被拒绝。

`observation_wire_encode_snapshot()` 和 `observation_wire_encode_change()` 会从逻辑模型对象创建有界的第一版帧。它们校验 UTF-8、身份、必需字段和 16 MiB 载荷上限。只有完整帧成功构建后才替换结果 vector。

`observation_session_decide()` 根据观察者 hello 和当前主机状态选择 `SNAPSHOT`、`CHANGES` 或 `REJECTED`。
只有观察者标识当前窗口且请求版本仍在保留历史覆盖范围内时才选择 `CHANGES`。新观察者、窗口变化或历史缺口选择
`SNAPSHOT`。版本、窗口和版本号拒绝原因写入结果对象，格式错误的主机状态返回 `INVALID_ARGUMENT`。

`observation_session_evaluate_controls()` 根据观察者已知的控件类型名称，为快照中的每个控件身份生成支持标记。
它不会修改快照中的原始类型和属性，因此不支持控件可以显示占位符，同时保留可查看状态。控件身份无效或类型为空时返回
`INVALID_ARGUMENT`，结果向量保持不变。

`ObservationSessionAccessPolicy` 让共享在会话边界上显式开启。共享关闭时，
`observation_session_filter_snapshot()` 返回空控件树。共享打开且 `visible_controls` 为空时表示所有控件，
填入身份后只选择这些控件，并自动包含它们的祖先以保持树有效。身份无效或重复时返回 `INVALID_ARGUMENT`，
结果保持不变。该策略只是进程内边界，不会授权传输连接。

`ObservationSessionClientRole::READ_ONLY` 不能执行操作。controller 角色只表示权限判断，模块目前没有操作通道。

`observation_session_filter_changes()` 对连续变化批次应用同一策略。如果隐藏变化会制造版本缺口，
它返回 `INVALID_STATE` 并保持输出不变，调用方必须先发送新的过滤快照再继续。共享关闭时返回空变化列表。

`observation_session_subscribe()` 把 `ObservationHost::subscribe()` 适配到同一策略，
同时返回过滤后的基线和主机的精确版本游标。调用方可以据此请求后续完整变化批次，再在发送前检查连续性。

`observation_session_decide_action()` 只校验操作请求，不执行操作。它用结构化决定拒绝格式错误、窗口不可用、只读角色、
关闭共享和不可见目标。只有可见的 `CONTROLLER` 请求会被接受，后续步骤才可以交给主机执行。

`observation_session_execute_action()` 会先获取主机新快照并运行这个决定，只有请求获准时才调用
`ObservationHost::record_action_if_revision()`。版本校验和动作追加在同一个主机锁操作中完成，
因此携带同一个预期版本的两个 controller 不会都记录动作。被拒绝的请求保持动作输出和主机版本不变。
它只记录逻辑意图，仍不会调用业务回调。

`ObservationActionHandler` 和 `observation_session_notify_action()` 单独定义回调交接。主机记录获准操作后，
调用方再通知 handler。无效变化类型会在 handler 运行前拒绝，handler 错误返回给调用方，不改变已经保存的观察记录。

传入 `ObservationSessionActionDispatchResult` 的重载还会报告 handler 是否被调用，
并保存它返回的 `ErrorCode`。因此，回调出错时已经提交的动作仍然是可观察的，
调用方可以单独报告集成失败。无效变化会保持 dispatch 结果不变，也不会调用 handler。

这个边界的通知有意保持无状态，并采用至少一次尝试语义。使用同一个
`ObservationChange` 再次调用函数会再次调用 handler。需要重试交付的应用应按变化的窗口和版本去重，
或让 handler 本身具备幂等性。

handler 接收调用方提供的已提交变化值。如果主机在通知前又记录了其他变化，
后续状态不会改写等待通知的动作，通知函数也不会重新获取快照。

操作请求携带 `expected_revision`。如果 controller 请求的预期版本与主机新快照不同，会以 `STALE_STATE` 拒绝，
不会运行 `record_action()` 或回调交接。

## 错误和所有权

所有操作使用 `noexcept` 并返回 `ErrorCode`。分配失败返回 `OUT_OF_MEMORY`。调用方拥有结果对象，成功后可以重复使用。快照操作失败时保持输出不变。

## 验证

[`test/model.cpp`](../../test/model.cpp) 覆盖挂载身份、树快照、属性和动作变化、移除、连续版本检查、重复版本处理，以及版本缺口后的快照恢复。
