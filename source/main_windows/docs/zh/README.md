# MainWindows API

[English](../README.md) · **简体中文**

`view_ferry::MainWindows` 表示一个顶级窗口。C++ 构造函数和析构函数只建立和释放安全的对象外壳。窗口创建放在显式的 `construct()` 操作中，这样调用方可以获得错误码。

| 头文件 | 命名空间 | CMake 目标 |
| --- | --- | --- |
| [`<view_ferry/main_windows.hpp>`](../../include/view_ferry/main_windows.hpp) | `view_ferry` | [`ViewFerry::main_windows`](../../CMakeLists.txt) |

## 接口索引

| 分类 | 接口 | 功能 |
| --- | --- | --- |
| 类型 | [`MainWindows`](#mainwindows) | 持有一个顶级窗口运行时 |
| 错误 | [`ErrorCode`](#errorcode) | 报告生命周期操作失败 |
| 状态 | [`MainWindowsState`](#mainwindowsstate) | 生命周期取值 |
| 状态 | [`state()`](#state) | 查询当前生命周期状态 |
| 生命周期 | [`construct()`](#construct) | 创建 UI 线程和顶级窗口 |
| Windows | [`D2D1WindowResources`](#d2d1windowresources) | 频繁开关窗口时复用 Direct2D 工厂 |
| 生命周期 | [`destruct()`](#destruct) | 关闭窗口并释放运行时 |
| 控件 | [`attach(Control&)`](#attach) | 创建自定义子窗口 |
| 控件 | [`attach(Control&, Control&)`](#attach) | 在已挂载控件下创建子控件 |
| 控件 | [`detach(Control&)`](#detach) | 销毁子窗口并解除关联 |
| 可见性 | [`show()`](#show) | 显示窗口 |
| 可见性 | [`show_inactive()`](#show_inactive) | 显示窗口且不请求激活 |
| 可见性 | [`hide()`](#hide) | 隐藏窗口并保留原生资源 |
| 可见性 | [`is_visible(bool&)`](#is_visible) | 查询窗口可见性 |
| 标题 | [`set_title(const std::string&)`](#set_title) | 设置 UTF-8 窗口标题 |
| 标题 | [`title(std::string&)`](#title) | 读取 UTF-8 窗口标题 |
| 几何 | [`set_position(int, int)`](#set_position) | 设置外框左上角位置 |
| 几何 | [`position(int&, int&)`](#position) | 读取外框左上角位置 |
| 外观 | [`set_theme()`、`theme()`](#窗口主题) | 切换和读取窗口主题 |
| 几何 | [`set_layout(Control&, const LayoutConstraints&)`](#set_layout) | 在 UI 线程解析并应用控件布局 |
| 几何 | [`clear_layout(Control&)`](#clear_layout) | 清除已挂载控件保存的布局策略 |
| 几何 | [`relayout()`](#relayout) | 重新应用全部保存策略并返回首个错误 |
| 几何 | [`set_size(unsigned int, unsigned int)`](#set_size) | 设置客户区尺寸 |
| 几何 | [`size(unsigned int&, unsigned int&)`](#size) | 读取客户区尺寸 |
| 窗口 | [`close()`](#close) | 请求窗口开始关闭 |
| 窗口 | [`wait_closed()`](#wait_closed) | 等待原生窗口销毁 |
| 线程 | [`join()`](#join) | 等待 UI 线程退出 |
| 观察 | [`observation_subscribe()`](#观察) | 获取快照和版本游标 |
| 观察 | [`observation_changes()`](#观察) | 读取某版本之后的变化 |
| 观察 | [`observation_page()`](#observation_page) | 分页读取当前窗口的变化 |
| 观察 | [`observation_prepare()`](#观察) | 准备可传输的过滤快照或增量 |
| 观察 | [`observation_prepare_page()`](#observation_prepare_page) | 准备一批有上限的增量，并记录本轮续读终点 |
| 交互 | [`interact()`](#interact) | 按主机授权查询控件、执行动作或核对回执 |

## 调用约定

- 默认构造的对象处于 `EMPTY` 状态，不拥有 UI 线程和原生窗口。
- `show()`、`close()` 和 `join()` 之前调用一次 `construct()`。这个调用会阻塞到 UI 线程报告窗口创建成功或失败。
- 构造失败并回到 `EMPTY` 后可以再次调用 `construct()`。运行时已经存在或已经停止时调用会返回 `ALREADY_CONSTRUCTED`。
- `destruct()` 幂等。它销毁原生窗口、停止消息循环、等待 UI 线程并释放内部状态。C++ 析构函数执行相同清理，但不返回错误码。
- `close()` 成功返回时，原生窗口已销毁，子控件已卸载。消息循环继续处理状态查询和清理请求。调用 `destruct()` 才会停止消息循环并释放运行时。
- `wait_closed()` 等待子控件完成销毁回调并解除挂载。运行时继续工作，直到调用 `destruct()`。
- 应用负责串行执行 `construct()`、`destruct()` 和对象析构。释放运行时前先停止提交新请求，并等其他调用方结束，包括正在等待关窗的线程。
- 在 Windows 上，专用的仅消息窗口负责在原生菜单、移动和拉伸期间处理同步请求。每条唤醒消息取出一个排队请求。顶级窗口关闭后调度窗口仍然存在，已接受的请求会收到执行结果或消息循环退出时的取消通知。
- 可以用 `-DVIEW_FERRY_X11=ON` 启用 [Linux X11 后端](linux_x11.md)。可移植构建没有原生后端，或启用 X11 却连不上显示服务时，`construct()` 返回 `WINDOW_CREATION_FAILED`，对象保持 `EMPTY`，需要已构造窗口的操作返回 `NOT_CONSTRUCTED`。
- 标题读写使用 UTF-8 字符串，并在 UI 线程完成操作后返回。派发前会复制输入字符串。
- Windows 下的位置使用当前 Win32 屏幕坐标空间中的窗口外框位置。尺寸使用当前后端的客户区单位，零值或大于 `INT_MAX` 的值会被拒绝。窗口跨显示器移动时，后端不会悄悄重缩放已有放置位置。
- 类不可复制、不可移动。构造后保持对象地址稳定。

## 接口详情

### `MainWindows`

```cpp
#include <string>
#include <view_ferry/control.hpp>
#include <view_ferry/error.hpp>
#include <view_ferry/layout.hpp>
#include <view_ferry/observation_interaction.hpp>
#include <view_ferry/observation_transport.hpp>

namespace view_ferry {
    enum class MainWindowsState : unsigned int;
    class MainWindows;
}  // namespace view_ferry

class view_ferry::MainWindows {
public:
    MainWindows() noexcept;
    ~MainWindows() noexcept;

    ErrorCode construct() noexcept;
    ErrorCode destruct() noexcept;
    ErrorCode attach(Control& control) noexcept;
    ErrorCode attach(Control& control, Control& parent) noexcept;
    ErrorCode detach(Control& control) noexcept;
    ErrorCode show() noexcept;
    ErrorCode show_inactive() noexcept;
    ErrorCode hide() noexcept;
    ErrorCode is_visible(bool& visible) const noexcept;
    ErrorCode set_title(const std::string& title) noexcept;
    ErrorCode title(std::string& result) const noexcept;
    ErrorCode set_position(int x, int y) noexcept;
    ErrorCode position(int& x, int& y) const noexcept;
    ErrorCode set_layout(Control& control,
                        const LayoutConstraints& constraints) noexcept;
    ErrorCode clear_layout(Control& control) noexcept;
    ErrorCode relayout() noexcept;
    ErrorCode set_theme(const Theme& theme) noexcept;
    ErrorCode theme(Theme& result) const noexcept;
    ErrorCode set_size(unsigned int width, unsigned int height) noexcept;
    ErrorCode size(unsigned int& width, unsigned int& height) const noexcept;
    ErrorCode close() noexcept;
    ErrorCode wait_closed() const noexcept;
    ErrorCode join() noexcept;
    ErrorCode observation_snapshot(ObservationSnapshot& result) const noexcept;
    ErrorCode observation_subscribe(
        ObservationSnapshot& result,
        ObservationRevision& cursor) const noexcept;
    ErrorCode observation_changes(
        ObservationRevision after,
        std::vector<ObservationChange>& result) const noexcept;
    ErrorCode observation_page(ObservationCursor after, std::size_t limit,
                               ObservationPage& result,
                               ObservationRevision through = 0) const noexcept;
    ErrorCode observation_prepare(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
        ObservationTransportBatch& batch,
        ObservationSessionDecisionResult& decision) const noexcept;
    ErrorCode observation_prepare_page(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
        ObservationTransportPage& result,
        ObservationRevision through = 0) const noexcept;
    ErrorCode interact(const InteractionAccess& access,
                       const InteractionRequest& request,
                       InteractionResult& result) noexcept;
    MainWindowsState state() const noexcept;
};
```

所有生命周期函数都声明为 `noexcept` 并返回明确的结果。公开头文件不暴露 Win32、Direct2D、线程句柄或 Event 句柄。

### `ErrorCode`

`ErrorCode` 定义在共享的 [`<view_ferry/error.hpp>`](../../../error/include/view_ferry/error.hpp) 头文件中。所有模块都使用这个枚举报告可恢复的操作结果。

| 值 | 含义 |
| --- | --- |
| `SUCCESS` | 请求的操作成功完成。 |
| `ALREADY_CONSTRUCTED` | 已经存在运行时时再次调用 `construct()`。 |
| `NOT_CONSTRUCTED` | 操作要求对象已经完成构造。 |
| `INVALID_STATE` | 当前生命周期状态不允许此操作。 |
| `OUT_OF_MEMORY` | 所需分配失败。 |
| `THREAD_START_FAILED` | UI 线程无法启动。 |
| `WINDOW_CLASS_REGISTRATION_FAILED` | Win32 窗口类注册失败。 |
| `WINDOW_CREATION_FAILED` | 顶级窗口创建失败。 |
| `WINDOW_OPERATION_FAILED` | UI 线程无法应用请求。 |
| `WINDOW_CLOSING` | 运行时正在关闭，不再接受此请求。 |
| `SELF_JOIN` | 调用线程就是窗口的 UI 线程。 |
| `THREAD_JOIN_FAILED` | 等待 UI 线程失败。 |
| `DESTRUCTION_FAILED` | 清理无法同步完成。 |

### `MainWindowsState`

```text
EMPTY -> CONSTRUCTING -> READY -> CLOSING -> DESTRUCTING -> STOPPED
                    \-> FAILED -> EMPTY
```

`EMPTY` 是初始状态。`CONSTRUCTING` 覆盖线程启动和原生窗口创建。`READY` 表示窗口线程和原生窗口已经准备好。窗口开始关闭时即进入 `CLOSING`，原生窗口销毁后仍保持该状态。消息循环继续处理清理请求和状态查询。`STOPPED` 表示 UI 线程已经退出。构造失败时先释放已取得的资源，再回到 `EMPTY`。

### `state()`

没有运行时时返回 `EMPTY`。其余情况下同步读取 UI 线程看到的状态。派发失败统一返回 `FAILED`，包括从另一窗口的 UI 线程调用而被拒绝。这个便捷查询不保留原始错误码。诊断时请检查具体操作的返回值，确认子控件清理完成请使用 `wait_closed()`。

### `construct()`

启动 UI 线程并等待它创建原生窗口和调度机制。无论成功或失败都会通知调用方。成功后窗口处于 `READY`，初始隐藏。

### `D2D1WindowResources`

普通的 `construct()` 在首次绘制时创建窗口独享的单线程工厂。如果应用频繁开关短生命周期
窗口，可以为这一批窗口保留一个[资源组](../../include/view_ferry/d2d1_window_resources.hpp)，
用 `construct_window` 代替 `window.construct()`。

```cpp
#include <view_ferry/d2d1_window_resources.hpp>

view_ferry::ErrorCode open_window(
    view_ferry::D2D1WindowResources& resources,
    view_ferry::MainWindows& window) noexcept {
    return resources.construct_window(window);
}
```

资源组在首次请求时创建多线程工厂。不同窗口可以并发创建。每个窗口保留独立的 UI 线程，
并持有一份工厂引用直到原生窗口销毁。每个控件都有单独的渲染目标。窗口创建失败后可以
继续使用该资源组重试。同一窗口的生命周期操作仍需串行执行。

`reset()` 释放缓存中的引用，启动失败后也可以使用。它可以和创建操作并发执行。
已经取得工厂引用的创建操作可以继续使用原来的工厂。析构也会释放缓存。析构前应等待
对资源组的调用结束。已经创建的窗口可以继续使用，也可以在渲染目标失效后重建目标。

窗口全部关闭后，资源组仍保留图形资源。Direct2D 会[串行处理对共享工厂及其资源的调用](https://learn.microsoft.com/en-us/windows/win32/direct2d/multi-threaded-direct2d-apps)。
多个窗口需要并行绘制时，优先保留各自的独立工厂。

### `destruct()`

请求关闭、等待 UI 线程退出并释放运行时。对象已经处于 `EMPTY` 时重复调用返回 `SUCCESS`。请在应用线程上、窗口回调外调用。所属 UI 线程调用返回 `SELF_JOIN`，其他窗口的 UI 线程调用返回 `INVALID_STATE`。

控件回调重入期间，显式销毁可能返回 `INVALID_STATE`。Windows 此时还会收起打开的菜单。保持控件存活，等回调退出后重试。若 C++ 窗口对象在原生菜单展开时离开作用域，Windows 后端会等回调退出再清理原生窗口，等线程结束后再释放存储。请先声明借用的控件、后声明窗口，或提前显式完成销毁。

### `attach()`

`attach(Control&)` 会在窗口 UI 线程把自定义子窗口直接创建到顶级窗口下，并等待 [Control](../../../control/docs/zh/README.md) 的 `on_create()` 成功后返回。`attach(Control&, Control&)` 会把控件创建到已挂载的父控件下。调用前父控件必须已经挂载到同一个 MainWindows 实例。应用保留控件所有权。重复挂载返回 `INVALID_STATE`。创建回调失败时框架销毁子窗口并返回回调错误。

如果窗口无法分配初始观察数据，`attach()` 返回 `OUT_OF_MEMORY` 并释放原生子控件。
应用可以用同一个控件重试挂载。

### `detach()`

`detach(Control&)` 在所属 UI 线程销毁子窗口并解除关联。存在已挂载子控件时不能直接卸载父控件，必须先卸载子控件。成功后可以把同一个控件挂载到其他窗口。关闭顶级父窗口也会卸载子窗口。应用必须等所有调用和回调结束才能析构控件。

两个操作在窗口未构造时返回 `NOT_CONSTRUCTED`，关闭后、释放运行时前返回 `WINDOW_CLOSING`。从其他窗口的 UI 线程同步提交、在控件回调中嵌套挂载或卸载、从错误的父窗口卸载均返回 `INVALID_STATE`。

### `show()`

窗口创建后默认隐藏。`show()` 和 `hide()` 共用一条设置可见性的消息，UI 线程执行后返回。显示操作完成不保证画面已经呈现在屏幕上。Windows 下，`show()` 刷新顶级窗口露出的背景，子控件交给消息循环绘制。调用返回时子控件可能仍在绘制。请勿依赖 `show()` 等待首帧或释放绘制所需的资源。

### `show_inactive()`

显示后台任务或预览窗口时，`show_inactive()` 可以让窗口显示而不主动申请焦点。它与 `show()` 走同一窗口线程，生命周期规则相同。对已激活窗口调用时不会使其失去焦点，用户之后仍可主动操作。可见窗口可能被其他窗口遮挡。

Windows 后端通过 [SetWindowPos](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowpos) 和 `SWP_NOACTIVATE` 显示窗口，保持现有堆叠顺序。X11 后端在映射隐藏窗口前设置[初始焦点提示](https://specifications.freedesktop.org/wm/latest/ar01s05.html)，是否采纳由窗口管理器决定。此后调用 `hide()` 再调用 `show()` 会恢复常规显示策略。

### `hide()`

隐藏窗口并保留原生窗口及 `READY` 状态。再次调用 `show()` 会显示同一个窗口。`close()` 则销毁原生窗口。在 Windows 上，隐藏窗口也会清除仍留在子控件上的键盘焦点。

### `is_visible()`

在 UI 线程查询原生窗口的可见性标志。成功时写入 `visible`，失败时保留原值。窗口被其他窗口遮挡时仍可能返回可见。

这三个接口都要求窗口处于 `READY`。未构造时返回 `NOT_CONSTRUCTED`，关闭后、释放运行时前返回 `WINDOW_CLOSING`。

### `set_title()`

复制有效的 UTF-8 标题，在当前后端转换后交给窗口 UI 线程设置。原生标题设置完成后返回。无效 UTF-8 返回 `INVALID_ARGUMENT`。

### `title()`

在窗口 UI 线程读取当前原生标题，并以 UTF-8 写入 `result`。操作失败时保留输出原值。

### `close()`

向所属线程请求关窗。控件回调期间重入会返回 `INVALID_STATE`，Windows 还会收起打开的菜单。回调结束后可以重试。关窗成功后子控件已卸载，消息循环仍可处理查询和 `destruct()`。

### `wait_closed()`

多个工作线程可以同时等待用户关窗或程序调用 `close()`。返回 `SUCCESS` 时，全部子控件的 `on_destroy()` 已返回，挂载关系已解除。Windows 在父窗口的 `WM_NCDESTROY` 阶段发出通知。如果还有其他线程正在使用控件，仍需等这些调用完成再释放控件对象。没有运行时时返回 `NOT_CONSTRUCTED`，所属 UI 线程调用返回 `SELF_JOIN`。等所有等待者返回后再调用 `destruct()`。

### `set_position()`

设置当前 Win32 屏幕坐标空间中的窗口外框左上角。虚拟桌面中的负坐标有效，并保留当前外框尺寸。调用会同步等待 UI 线程完成。

### `position()`

读取当前 Win32 屏幕坐标空间中的窗口外框左上角。操作失败时保留输出引用原值。


### 窗口主题

`set_theme(const Theme&)` 替换当前窗口的主题并对后代执行重排。`theme(Theme&)` 复制当前值。两者使用窗口线程，窗口构造前返回 `NOT_CONSTRUCTED`。默认使用浅色。颜色、字体、间距、圆角和悬停过渡的范围见[主题说明](../../../control/docs/zh/theme.md)。

当约束宽度或高度为 `layout_content()` 时，窗口用控件的 `measure()` 结果解析尺寸。文字变化会合并重排请求。需要同步读取新几何时，可以显式调用 `relayout()`。

### `set_layout()`

`set_layout(Control&, const LayoutConstraints&)` 在根控件上使用顶级窗口客户区，在嵌套控件上使用已挂载父控件的客户区。解析、尺寸更新和位置更新都在所属 UI 线程上执行。调用成功后会为这次挂载保存约束。顶级窗口或父控件客户区尺寸变化后，系统会在所属 UI 线程自动重新解析并应用保存的约束。约束无效、结果尺寸为零、控件未挂载或窗口正在关闭时返回错误，也不会保存布局策略。直接的 `set_position()` 和 `set_size()` 接口仍可用于明确设置几何。当前自动重排不会单独发布布局事件，已有的 `x`、`y`、`width` 和 `height` 变化仍可通过观察流获取。

### `clear_layout()`

`clear_layout(Control&)` 会清除已挂载控件保存的布局策略，但不会改变当前矩形。顶级窗口或父控件客户区变化后，后续的直接几何请求会保持不变。控件必须挂载到这个 `MainWindows` 实例。

### `relayout()`

`relayout()` 会在所属 UI 线程上按照挂载顺序重新应用保存的策略。原生尺寸通知会递归触发下一层，因此父控件先于后代控件处理。函数返回观察到的首个错误。无法解析策略的控件会保持原矩形，其他保存策略仍会继续处理。原生尺寸变化触发的自动重排使用同样的顺序，但错误不会通过尺寸消息返回。

### `set_size()`

设置当前后端客户区单位中的尺寸。后端会先加上原生边框和标题栏尺寸，再调用 Win32。尺寸为零或大于 `INT_MAX` 时返回 `INVALID_ARGUMENT`。需要物理像素策略的应用应在构造窗口前确定进程 DPI 策略。Windows 发送 `WM_DPICHANGED` 时，后端会重建子控件 Direct2D 目标并重新应用已保存的布局约束，不会静默缩放公开的坐标值。

### `size()`

读取客户区像素尺寸。操作失败时保留输出引用原值。

### `join()`

等待 UI 线程退出。所属 UI 线程调用返回 `SELF_JOIN`。单独调用 `close()` 后消息循环仍在运行，直接调用 `join()` 可能一直等待。等待关窗请用 `wait_closed()`。正常清理调用 `destruct()`，它会在内部等待线程退出。

### 观察

调用 `observation_prepare()` 和 `observation_prepare_page()` 时请包含
[`<view_ferry/observation_transport.hpp>`](../../../observation/include/view_ferry/observation_transport.hpp)。
这两个接口和本地查询共用窗口线程的串行命令路径，让准备好的快照及后续修订反映原生控件更新顺序。
准备过程可能分配内存和编码帧。调用返回后，由传输线程发送这些帧。该接口不读写管道或套接字，
也不会调用应用回调。

共享策略变化后应请求新快照。策略保持一致时，观察端可使用最后一次应用的窗口身份和修订号继续接收。
过滤会跳过所请求的修订时，发布端发送新的过滤快照。握手被拒绝时函数返回 `SUCCESS`，
决策为 `REJECTED` 且没有帧。返回错误码时，此次调用不会改动批次或决策。

`observation_snapshot()` 和 `observation_changes()` 为当前窗口提供进程内观察模型。它们在所属 UI 线程执行，并在请求的状态复制完成后返回。成功挂载的控件会得到主机分配的身份。控件类型来自 `Control::observation_type()`，默认值为 `"control"`。内置 Button 和 TextEdit 分别报告 `"button"` 与 `"text_edit"`。

`observation_subscribe()` 会在同一个串行 UI 命令路径上获取逻辑控件树和版本游标。随后调用 `observation_changes(cursor, result)`，即可收到所有更大版本的保留变化。运行时会保留这些历史，因此基线和后续查询之间发生的变化不会丢失。在观察者上应用动作或属性记录不会调用应用回调。

第一次挂载产生版本一。显式卸载，以及关闭窗口导致的销毁，都会发布 `REMOVE` 变化。`observation_changes(after, result)` 按顺序返回所有版本大于 `after` 的保留变化。传入大于当前版本的版本号返回 `INVALID_ARGUMENT`，失败时保持结果不变。当前实现会把全部进程内变化保留到 `MainWindows` 运行时析构。

观察数据包含逻辑身份、控件类型，以及基础的 `x`、`y`、`width`、`height`、`visible` 和 `enabled` 属性。这些属性会在挂载时初始化，并由对应的 Control 操作更新。内置 Button 和 TextEdit 还会把当前 UTF-8 值作为 `text` 属性发布，既覆盖挂载时的初始值，也覆盖公开请求或本地编辑路径产生的值变化。一次完成的 Button 激活会在应用回调执行前发布稳定的 `click` 动作，因此回调产生的属性变化会获得更晚的版本。它不包含指针、HWND、设备资源或应用回调。每个 ObservationHost 都会获得进程内非零窗口身份，因此不同 MainWindows 实例产生的快照可以区分。

### `observation_page()`

从 `ObservationCursor{snapshot.window, snapshot.revision}` 开始读取快照之后
的变化。首次调用传入 `through == 0`，由窗口 UI 线程记录当前版本作为终点。
每页按版本顺序返回区间 `(after.revision, through]` 内最多 `limit` 条变化。
`page.next` 是本页结束时的游标，`page.through` 是固定终点。
当 `page.has_more()` 为 true 时，将两者传给下一次调用。期间新增的变化可在
下一轮传入 `through == 0` 读取。空页的 `next.revision == through`，该区间
已读完。

`limit` 为零、未提供窗口身份、版本超出当前值或终点早于游标时，返回
`INVALID_ARGUMENT`。带有其他窗口运行时的非零身份时返回 `INVALID_STATE`，
包括对同一个 `MainWindows` 对象重新构造后继续使用旧游标。失败时整个输出页
保持不变。原生窗口关闭后，只要运行时仍接受观察请求，就能读取最终的
`REMOVE` 记录。运行时未构造时返回 `NOT_CONSTRUCTED`。派发器关闭导致请求
无法执行时返回 `WINDOW_CLOSING`。分页限制每次复制返回的记录数，历史仍保留
至运行时析构。

### `observation_prepare_page()`

使用 `observation_prepare_page(hello, policy, result)` 取得过滤快照或下一批
已编码的有界增量。每批 `CHANGES` 最多 1,024 帧，所有完整编码帧加起来最多
64 MiB。该操作在窗口 UI 线程执行，返回前请保持 `hello` 和 `policy` 不变。
返回后再发送帧，等查看端确认应用完毕再推进游标。

`through` 为零时，将当前最新版本记为本轮追赶终点。
`result.decision.revision` 是本批结束版本。若 `result.has_more()` 为 true，
用已应用批次的 decision 更新下一份 hello 的 `last_window` 和 `last_revision`，
并传回 `result.through`，继续使用相同共享策略。追赶本区间完成后，可再次传入
零值开始下一轮。遇到隐藏变化或共享策略下无法安全发送的结构变化时，改为
返回当前版本的过滤快照，并将本轮终点设到该版本。共享策略变化后重新获取快照。

非零 `through` 早于已确认版本或晚于主机当前版本时，返回 `INVALID_ARGUMENT`。
被拒绝的 hello 返回 `SUCCESS` 和 `REJECTED` 决策，帧列表为空。运行时未构造
时返回 `NOT_CONSTRUCTED`，派发器关闭时可能返回 `WINDOW_CLOSING`。
原生窗口关闭后，只要运行时还接受命令，就可以继续读取观察记录。
调用失败时，`result` 保持不变。现有 `observation_prepare()` 仍可用于单批读取。

### `interact()`

`interact(access, request, result)` 在窗口 UI 线程同步处理查询、点击或回执请求。主机为每次调用提供可信的 `InteractionAccess`。`access` 和 `request` 只在调用期间借用，返回前必须保持有效且不变。工作线程会等待，当前窗口的 UI 线程会处理排队消息，来自其他窗口 UI 线程的同步调用返回 `INVALID_STATE`。

`InteractionAccess::clicks_enabled` 可以借用一个主机持有的 `std::atomic<bool>`。
指针在调用期间保持不变，指向的开关至少存活到调用返回。窗口线程在处理每次请求时读取开关，
因此已经排队的请求也会看到撤权。值为 `false` 时，查询仍返回过滤后的控件树，
可点击列表为空，调用和回执查询返回 `DENIED`。空指针保留原有静态授权规则。
关闭权限不会中断已经获准执行的回调。此开关不进入线路报文。

返回 `SUCCESS` 表示已生成结果。`result.status` 区分查询成功、动作完成、尚未确认和拒绝。失败时 `result` 保留原值。未构造返回 `NOT_CONSTRUCTED`，关闭期间返回 `WINDOW_CLOSING`，无效共享列表返回 `INVALID_ARGUMENT`，分配失败返回 `OUT_OF_MEMORY`，投递失败返回 `WINDOW_OPERATION_FAILED`。销毁窗口运行时前先停止接收请求并等待调用结束。

窗口按挂载标识解析真实按钮。回调运行期间不持有观察锁，同一请求重入返回 `PENDING`。回调返回后才能关闭窗口或直接卸载控件。详见[交互协议与示例](../../../../docs/protocol/zh/observation_interaction.md)和[集成测试](../../test/interaction.cpp)。

## 使用示例

```cpp
#include <view_ferry/main_windows.hpp>

int main() {
    view_ferry::MainWindows window;
    if (window.construct() != view_ferry::ErrorCode::SUCCESS) {
        return 1;
    }
    if (window.show() != view_ferry::ErrorCode::SUCCESS) {
        return 1;
    }
    return window.destruct() == view_ferry::ErrorCode::SUCCESS ? 0 : 1;
}
```

成功构造后即使提前返回，C++ 析构函数也会关闭窗口。需要区分关闭请求已接受还是被拒绝时，正式调用方应记录或处理 `close()` 返回的错误码。
