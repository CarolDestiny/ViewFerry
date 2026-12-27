# Error API

[English](../README.md) · **简体中文**

`view_ferry::ErrorCode` 是 ViewFerry 所有可恢复操作共享的结果类型。它是一个与平台无关的纯头文件模块。

| 头文件 | 命名空间 | CMake 目标 |
| --- | --- | --- |
| [`<view_ferry/error.hpp>`](../../include/view_ferry/error.hpp) | `view_ferry` | [`ViewFerry::error`](../../CMakeLists.txt) |

## 接口详情

```cpp
#include <view_ferry/error.hpp>

namespace view_ferry {
    enum class ErrorCode : std::uint32_t;
}
```

高 16 位表示错误类别，低 16 位表示该类别中的具体结果。`SUCCESS` 始终为零。

| 类别 | 范围 | 示例 |
| --- | --- | --- |
| 通用 | `0x00000000`–`0x0000ffff` | `INVALID_ARGUMENT`、`INVALID_STATE` |
| 线程与同步 | `0x00010000`–`0x0001ffff` | `THREAD_START_FAILED`、`SELF_JOIN` |
| 窗口 | `0x00020000`–`0x0002ffff` | `WINDOW_CREATION_FAILED`、`WINDOW_CLOSING` |
| 模型 | `0x00030000`–`0x0003ffff` | `MODEL_READ_ONLY`, `MODEL_HISTORY_UNAVAILABLE` |
| 远程会话 | `0x00040000`–`0x0004ffff` | `TRANSPORT_FAILED`, `TRANSPORT_TIMEOUT`, `PEER_REJECTED`, `PROTOCOL_ERROR` |

每个操作都返回自己的 `ErrorCode`。库不提供共享的最近错误变量，因此并发调用不会覆盖彼此的结果。

模块可以在已有类别中增加错误值，但该结果必须属于共享的公开约定。平台原生错误由后端映射后再返回给公开接口。
