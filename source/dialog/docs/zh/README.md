# Dialog API

[English](../README.md) · **简体中文**

`view_ferry::Dialog` 管理对话框的生命周期和结果。原生窗口内容、模态窗口的
输入屏蔽和焦点管理由应用负责。

| 头文件 | 命名空间 | CMake 目标 |
| --- | --- | --- |
| [`<view_ferry/dialog.hpp>`](../../include/view_ferry/dialog.hpp) | `view_ferry` | [`ViewFerry::dialog`](../../CMakeLists.txt) |

## 接口索引

| 接口 | 功能 |
| --- | --- |
| [`Dialog`](#构造) | 管理应用提供的对话框内容 |
| [`DialogMode` / `construct()`](#构造) | 选定模式，初始化生命周期 |
| [`open()` / `on_open()`](#打开) | 初始化内容，可选择等待关闭 |
| [`close()` / `on_close()`](#关闭) | 保存结果并执行清理 |
| [`DialogResult` / `join()` / `result()` / `DialogState` / `state()`](#完成和状态) | 等待清理，查询结果或当前状态 |

## 接口详情

### 构造

`construct(MainWindows& owner, DialogMode mode)` 借用一个就绪的窗口，并把
对话框重置为 `EMPTY`。支持 `MODELESS` 和 `MODAL` 两种模式。关闭或打开失败后，
可以再次调用 `construct()` 开始下一轮。所属窗口尚未就绪或上一轮仍有操作在
进行时，返回 `INVALID_STATE`。所有对话框调用和回调返回前，保持两个对象存活。

### 打开

`open()` 在调用线程执行受保护的 `on_open()`。初始化失败时返回回调的错误码。
`MODELESS` 模式在打开后返回，`MODAL` 模式等待关闭回调结束。如果模态打开会阻塞
所属窗口的 UI 线程，则返回 `SELF_JOIN`。对话框已打开时再次调用 `open()`
会成功。尚未构造、正在转换状态或已经关闭时，返回 `INVALID_STATE`。

### 关闭

`close(const DialogResult& result)` 保存结果，并在调用线程执行受保护的
`on_close(result)`。`on_open()` 执行期间会暂存第一次关闭请求。初始化成功后，
由打开线程执行关闭回调。初始化失败则丢弃暂存请求。打开前、开始关闭后或已暂存
关闭请求时，再调用 `close()` 返回 `INVALID_STATE`。

### 完成和状态

- `join()` 等待关闭回调返回。如果等待会阻塞对话框回调或所属窗口的 UI 线程，
  则返回 `SELF_JOIN`。尚未打开或打开失败时，返回 `INVALID_STATE`。
- `result(DialogResult& out) const` 复制已保存的结果。结果包含由应用定义的
  整数 `code` 和布尔标志 `accepted`。结果不可用时，返回 `INVALID_STATE`，
  并保留 `out` 的原值。执行 `on_close()` 期间结果就可能可用。需要确认清理
  完成时，调用 `join()`。
- `state() const` 返回当前 `DialogState`。内部状态分配失败时，`state()`
  返回 `FAILED`，返回类型为 `ErrorCode` 的操作报告 `OUT_OF_MEMORY`。

## 示例

示例打开一个非模态对话框，然后用代码提交确认结果。交互应用可以在自己的事件
处理函数中调用 `close()`。

```cpp
#include <view_ferry/dialog.hpp>
#include <view_ferry/main_windows.hpp>

int main() {
    using view_ferry::Dialog;
    using view_ferry::DialogMode;
    using view_ferry::DialogResult;
    using view_ferry::ErrorCode;
    using view_ferry::MainWindows;

    MainWindows owner;
    Dialog dialog;
    if (owner.construct() != ErrorCode::SUCCESS ||
        dialog.construct(owner, DialogMode::MODELESS) != ErrorCode::SUCCESS ||
        dialog.open() != ErrorCode::SUCCESS) {
        return 1;
    }

    DialogResult accepted;
    accepted.accepted = true;
    if (dialog.close(accepted) != ErrorCode::SUCCESS ||
        dialog.join() != ErrorCode::SUCCESS) {
        return 1;
    }

    DialogResult result;
    if (dialog.result(result) != ErrorCode::SUCCESS || !result.accepted) {
        return 1;
    }
    return 0;
}
```

[生命周期测试](../../test/lifecycle.cpp)还覆盖模态等待和打开过程中收到关闭请求的情形。
