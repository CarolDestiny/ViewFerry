# Error API

**English** · [简体中文](zh/README.md)

`view_ferry::ErrorCode` is the shared result type for recoverable ViewFerry operations. It is a header-only, platform-independent module.

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/error.hpp>`](../include/view_ferry/error.hpp) | `view_ferry` | [`ViewFerry::error`](../CMakeLists.txt) |

## API reference

```cpp
#include <view_ferry/error.hpp>

namespace view_ferry {
    enum class ErrorCode : std::uint32_t;
}
```

The upper 16 bits identify the error category. The lower 16 bits identify the result within that category. `SUCCESS` is always zero.

| Category | Range | Examples |
| --- | --- | --- |
| Common | `0x00000000`–`0x0000ffff` | `INVALID_ARGUMENT`, `INVALID_STATE` |
| Threads and synchronization | `0x00010000`–`0x0001ffff` | `THREAD_START_FAILED`, `SELF_JOIN` |
| Windows | `0x00020000`–`0x0002ffff` | `WINDOW_CREATION_FAILED`, `WINDOW_CLOSING` |
| Models | `0x00030000`–`0x0003ffff` | `MODEL_READ_ONLY`, `MODEL_HISTORY_UNAVAILABLE` |
| Remote sessions | `0x00040000`–`0x0004ffff` | `TRANSPORT_FAILED`, `TRANSPORT_TIMEOUT`, `PEER_REJECTED`, `PROTOCOL_ERROR` |

Every operation returns its own `ErrorCode`. The library does not expose a shared last-error variable, so concurrent calls cannot overwrite one another's result.

Modules may add values to an existing category when the result is part of the shared public contract. Platform-specific native errors are mapped by the backend before they reach a public API.
