# 观察载荷测量

[English](../observation_payloads.md) · **简体中文**

这些是当前进程内观察模型的逻辑内容测量，用于为未来线上表示建立基线。它们不代表已经确定的序列化格式。

## 统计模型

临时统计模型使用固定宽度的 `uint64` 表示身份和版本，使用一个字节表示变化类型，并为每个 UTF-8 字符串加入四字节字节长度前缀。快照包含窗口身份、版本、控件数量、控件身份、父级身份、类型字符串、属性数量以及属性名和值字符串。属性变化包含版本、类型、身份、属性名和值。动作变化包含版本、类型、身份和动作字符串。

统计值不包含传输封装、压缩、加密、校验和协议版本字段。在线路编码确定之前，这些数据用于比较状态形状。

## 基线

基线是一个 `button` 控件，初始属性为 `x=0`、`y=0`、`width=1`、`height=1`、`visible=true`、`enabled=true` 和 `text=Save`。

| 逻辑载荷 | 字节数 |
| --- | ---: |
| 一个 button 的快照 | 153 |
| 一条属性变化 `text=Save now` | 37 |
| 一条动作变化 `click` | 26 |

[`source/observation/test/payload_sizes.cpp`](../../../source/observation/test/payload_sizes.cpp) 会在 Debug 和 Release 测试套件中计算并断言这些逻辑值。它们只用于比较状态形状，和下面的线路测量分开。

## 确定性的线路夹具

第一份线路夹具使用一个只有 `text=Save` 属性的 `button` 控件，然后把该属性改成 `Save now`。编码器分别报告载荷和完整的第一版帧。完整帧额外包含固定的 28 字节观察帧头。

| 编码项目 | 载荷字节数 | 完整帧字节数 |
| --- | ---: | ---: |
| 最小快照 | 50 | 78 |
| 一条属性变化 `text=Save now` | 29 | 57 |

夹具位于 [`source/observation/test/bandwidth_fixture.cpp`](../../../source/observation/test/bandwidth_fixture.cpp)，每个构建预设都会运行 `observation.bandwidth_fixture`。完整帧一列包含 ViewFerry 线路帧头，但不包含传输封装、压缩、加密、校验和、连接握手以及具体网络实现的额外开销。

同一夹具还会连续应用八次等长更新，从 `text=State 00` 到 `text=State 07`，并为每次变化重新编码。每次更新仍是 29 字节载荷和 57 字节完整帧，序列合计 232 字节载荷和 456 字节完整帧。这是变化流的字节数回归，不是吞吐率测量。

夹具还会覆盖一次订阅交接。它在 `text=Save` 基线调用 `subscribe()`，应用三次等长更新，再调用 `changes_since(cursor)` 并编码返回记录。交接包含一个 50 字节快照载荷和三个各 29 字节的变化载荷，合计 137 字节载荷。ViewFerry 完整帧合计 249 字节，其中快照为 78 字节，变化为 171 字节。
